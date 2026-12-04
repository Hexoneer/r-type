/*
** NetServer
** File description:
** NetServer
*/

#include "NetServer.hpp"
#include <filesystem>
#include "../Log.hpp"
#include "../Exception.hpp"
#include <algorithm>
#include <iostream>
#include <string>
#include <system_error>

namespace rtype::server {

	NetServer::NetServer(uint16_t port)
	try : _socket(_ctx, port), _timeoutTimer(_ctx), _resendTimer(_ctx), _sampleTimer(_ctx), _accounts(ACCOUNTS_PATH), _rng(std::random_device{}())
	{
		_accounts.load();
	} catch (const std::system_error &e) {
		throw NetworkException("cannot open UDP port " + std::to_string(port) + ": " + e.what());
	}

	NetServer::~NetServer()
	{
		stop();
	}

	void NetServer::start()
	{
		if (_thread.joinable())
			return;

		_ctx.restart();
		_socket.startReceive(
			[this](const uint8_t *data, std::size_t size, const net::UdpSocket::Endpoint &from) {
				onReceive(data, size, from);
			});
		scheduleTimeoutCheck();
		scheduleResend();

		// Its folder may be missing (an installed server): made first.
		std::error_code dirError;
		std::filesystem::create_directories(std::filesystem::path(STATS_PATH).parent_path(), dirError);
		_statsFile.open(STATS_PATH);
		if (!_statsFile)
			LogLine(LogLine::Level::Error) << "[server] Cannot open " << STATS_PATH << ", the traffic will not be saved";
		_statsFile << "time_s,who,out_Bps,out_kbps,out_pps,in_Bps,in_kbps,in_pps\n";
		_statsStart = std::chrono::steady_clock::now();
		_lastSample = _statsStart;
		scheduleSample();

		try {
			_thread = std::thread([this]() {
				_ctx.run();
			});
		} catch (const std::system_error &e) {
			throw NetworkException(std::string("cannot start the network thread: ") + e.what());
		}
	}

	void NetServer::stop()
	{
		if (!_thread.joinable())
			return;

		_ctx.stop();
		_thread.join();
		_statsFile.close();
	}

	std::optional<NetServer::Seat> NetServer::findPlayer(const net::UdpSocket::Endpoint &endpoint) const
	{
		for (const auto &[roomId, room] : _rooms) {
			for (std::size_t i = 0; i < room.second.size(); ++i) {
				if (room.second[i] && room.second[i]->endpoint == endpoint)
					return Seat{roomId, static_cast<uint8_t>(i)};
			}
		}
		return std::nullopt;
	}

	// Free slot of the requested room (an id below MAX_ROOMS, opened if it is not open),
	// or with ANY_ROOM the first free slot of an open room or of a new room with the smallest free id.
	// A room opened here plays @p level, checked by handleConnect().
	std::variant<NetServer::Seat, protocol::RefuseReason> NetServer::findFreeSeat(uint32_t roomId, uint8_t level,
		const std::vector<uint16_t> &rules)
	{
		using protocol::RefuseReason;

		auto freeSlot = [](const Room &room) -> std::optional<uint8_t> {
			for (std::size_t i = 0; i < room.second.size(); ++i) {
				if (!room.second[i])
					return static_cast<uint8_t>(i);
			}
			return std::nullopt;
		};

		if (roomId == protocol::ANY_ROOM) {
			for (const auto &[id, room] : _rooms) {
				if (std::optional<uint8_t> slot = freeSlot(room))
					return Seat{id, *slot};
			}
			if (_rooms.size() >= MAX_ROOMS)
				return RefuseReason::ServerFull;
			// Fewer than MAX_ROOMS rooms, all of them below MAX_ROOMS: a free id is always found.
			for (roomId = 0; _rooms.count(roomId); ++roomId)
				;
		} else {
			if (roomId >= MAX_ROOMS)
				return RefuseReason::InvalidRoom;
			// With MAX_ROOMS rooms open, every valid id is open: no need to check the limit.
			auto room = _rooms.find(roomId);
			if (room != _rooms.end()) {
				std::optional<uint8_t> slot = freeSlot(room->second);
				if (!slot)
					return RefuseReason::RoomFull;
				return Seat{roomId, *slot};
			}
		}
		// A new generation: the messages still sent by a previous opening of this id are dropped.
		_rooms.emplace(roomId, Room{_nextGeneration++, {}});
		_roomLevels[roomId] = level;
		_roomRules[roomId] = _ruleSet.sanitize(rules);
		return Seat{roomId, 0};
	}

	std::optional<NetServer::ClientSession> *NetServer::session(Seat seat)
	{
		const auto &[roomId, playerId] = seat;
		auto room = _rooms.find(roomId);
		if (room == _rooms.end() || playerId >= protocol::MAX_PLAYERS)
			return nullptr;
		return &room->second.second[playerId];
	}

	bool NetServer::acceptSequence(ClientSession &client, uint32_t sequence, protocol::OpCode opcode)
	{
		// An older input or voice frame is replaced by a newer one: dropped when it arrives late.
		const bool keepOlder = opcode != protocol::OpCode::PlayerInput && opcode != protocol::OpCode::Heartbeat
			&& opcode != protocol::OpCode::VoiceSend;

		return client.received.accept(sequence, keepOlder);
	}

	void NetServer::sendRaw(Seat seat, protocol::OpCode opcode, const std::vector<uint8_t> &payload)
	{
		std::optional<ClientSession> *client = session(seat);
		if (!client || !*client)
			return;

		try {
			uint32_t sequence = (*client)->sendSequence++;
			std::vector<uint8_t> packet = sendPacket((*client)->endpoint, sequence, opcode, payload);
			(*client)->traffic.packetsSent++;
			(*client)->traffic.bytesSent += packet.size();

			if (protocol::isReliable(opcode))
				(*client)->pending.track(sequence, packet, std::chrono::steady_clock::now());
		} catch (const protocol::ProtocolError &e) {
			LogLine(LogLine::Level::Error) << "[server] Failed to send packet to player " << static_cast<int>(seat.second)
				<< " of room " << seat.first << ": " << e.what();
		}
	}

	std::vector<uint8_t> NetServer::sendPacket(const net::UdpSocket::Endpoint &to, uint32_t sequence, protocol::OpCode opcode, const std::vector<uint8_t> &payload)
	{
		std::vector<uint8_t> packet = protocol::buildPacket(opcode, sequence, payload);
		_socket.sendTo(packet, to);
		return packet;
	}

	std::map<uint64_t, NetServer::LoginEntry>::iterator NetServer::findLogin(const std::string &username)
	{
		return std::find_if(_tokens.begin(), _tokens.end(),
			[&username](const auto &login) { return login.second.username == username; });
	}

	void NetServer::handleAuth(const net::UdpSocket::Endpoint &from, protocol::OpCode opcode, const std::vector<uint8_t> &payload)
	{
		using protocol::AuthResult;

		std::string username;
		AuthResult result = AuthResult::Ok;

		if (opcode == protocol::OpCode::Register) {
			std::optional<protocol::RegisterMsg> msg = protocol::decode<protocol::RegisterMsg>(opcode, payload);
			if (!msg)
				return;
			username = msg->username;
			result = _accounts.registerAccount(msg->username, msg->password);
		} else {
			std::optional<protocol::LoginMsg> msg = protocol::decode<protocol::LoginMsg>(opcode, payload);
			if (!msg)
				return;
			username = msg->username;
			result = _accounts.checkLogin(msg->username, msg->password);
		}

		uint64_t token = 0;
		if (result == AuthResult::Ok) {
			auto login = findLogin(username);
			if (login == _tokens.end()) {
				do {
					token = _rng();
				} while (token == 0 || _tokens.count(token));
				_tokens[token] = LoginEntry{username, from, std::chrono::steady_clock::now()};
			} else if (login->second.endpoint == from) {
				// The client sent its login again (the answer was lost): it keeps its token.
				token = login->first;
				login->second.loginTime = std::chrono::steady_clock::now();
			} else {
				result = AuthResult::AlreadyLoggedIn;
			}
		}

		protocol::AuthResultMsg msg(result);
		msg.token = token;
		msg.admin = result == AuthResult::Ok && _accounts.isAdmin(username);
		protocol::BinaryWriter writer;
		msg.serialize(writer);
		sendPacket(from, 0, protocol::AuthResultMsg::opcode, writer.getData());
	}

	bool NetServer::allowPacket(ClientSession &session)
	{
		const auto now = std::chrono::steady_clock::now();

		if (now - session.windowStart >= std::chrono::seconds(1)) {
			if (session.droppedInWindow > 0)
				LogLine(LogLine::Level::Info) << "[rate] " << session.username << " : "
						<< session.droppedInWindow << " packets dropped";
			session.windowStart = now;
			session.packetsInWindow = 0;
			session.droppedInWindow = 0;
		}
		if (session.packetsInWindow >= MAX_PACKETS_PER_SECOND) {
			session.droppedInWindow++;
			return false;
		}
		session.packetsInWindow++;
		return true;
	}

	void NetServer::handleConnect(const net::UdpSocket::Endpoint &from, const protocol::ConnectMsg &msg)
	{
		const uint32_t roomId = msg.roomId;
		const uint8_t level = msg.level;
		const uint64_t token = msg.token;

		auto sendConnectAck = [this](Seat seat) {
			protocol::ConnectAckMsg ack(seat.first, seat.second, _roomLevels.at(seat.first));
			protocol::BinaryWriter writer;
			ack.serialize(writer);
			sendRaw(seat, protocol::ConnectAckMsg::opcode, writer.getData());
		};
		// The client is not seated: the answer goes straight to its endpoint.
		auto sendRefused = [this, &from](protocol::RefuseReason reason) {
			protocol::ConnectRefusedMsg refused(reason);
			protocol::BinaryWriter writer;
			refused.serialize(writer);
			sendPacket(from, 0, protocol::ConnectRefusedMsg::opcode, writer.getData());
		};

		auto login = _tokens.find(token);
		if (login == _tokens.end()) {
			sendRefused(protocol::RefuseReason::NotAuthenticated);
			return;
		}

		std::optional<Seat> existing = findPlayer(from);
		if (existing) {
			// The client starts over: forget its old session, the game sees it leave and come back.
			(*session(*existing))->lastSeen = std::chrono::steady_clock::now();
			(*session(*existing))->pending.clear();
			sendConnectAck(*existing);
			(*session(*existing))->received.reset();
			_events.push(makeEvent(NetEvent::Type::Disconnected, *existing));
			_events.push(makeEvent(NetEvent::Type::Connected, *existing));
			return;
		}

		// Checked even to join an open room: a client only asks for the levels it was given.
		if (level >= _levelCount) {
			sendRefused(protocol::RefuseReason::InvalidLevel);
			return;
		}
		std::variant<Seat, protocol::RefuseReason> result = findFreeSeat(roomId, level, msg.rules);
		if (const protocol::RefuseReason *reason = std::get_if<protocol::RefuseReason>(&result)) {
			sendRefused(*reason);
			return;
		}
		Seat seat = std::get<Seat>(result);

		*session(seat) = ClientSession{from, std::chrono::steady_clock::now()};
		(*session(seat))->username = login->second.username;
		(*session(seat))->connectedAt = std::chrono::steady_clock::now();

		sendConnectAck(seat);
		_events.push(makeEvent(NetEvent::Type::Connected, seat));
	}

	// Asked from the menu, seated or not: the client is found by the token of its login.
	void NetServer::handleSettings(const net::UdpSocket::Endpoint &from, protocol::OpCode opcode, const std::vector<uint8_t> &payload)
	{
		uint64_t token = 0;
		std::optional<protocol::Settings> toSave;

		if (opcode == protocol::OpCode::SettingsSave) {
			std::optional<protocol::SettingsSaveMsg> msg = protocol::decode<protocol::SettingsSaveMsg>(opcode, payload);
			if (!msg)
				return;
			token = msg->token;
			toSave = msg->settings;
		} else {
			std::optional<protocol::SettingsRequestMsg> msg = protocol::decode<protocol::SettingsRequestMsg>(opcode, payload);
			if (!msg)
				return;
			token = msg->token;
		}

		auto login = _tokens.find(token);
		// Another endpoint with the token (stolen, or an old login) must not touch the account.
		if (login == _tokens.end() || login->second.endpoint != from)
			return;
		const std::string &username = login->second.username;

		if (toSave)
			_accounts.setSettings(username, *toSave);

		// Also the answer to a SettingsSave: what is stored now, as a confirmation.
		protocol::SettingsMsg answer(_accounts.getSettings(username));
		protocol::BinaryWriter writer;
		answer.serialize(writer);
		sendPacket(from, 0, protocol::SettingsMsg::opcode, writer.getData());
	}

	void NetServer::handleChat(Seat seat, const std::vector<uint8_t> &payload)
	{
		std::optional<protocol::ChatSendMsg> msg = protocol::decode<protocol::ChatSendMsg>(protocol::OpCode::ChatSend, payload);
		if (!msg)
			return;

		ClientSession &client = **session(seat);
		auto now = std::chrono::steady_clock::now();
		if (now - client.lastChatTime < CHAT_COOLDOWN)
			return;
		client.lastChatTime = now;

		try {
			protocol::ChatMessageMsg chat(client.username, msg->text);
			protocol::BinaryWriter writer;
			chat.serialize(writer);
			LogLine(LogLine::Level::Info) << "[chat] room " << seat.first << " " << client.username << ": " << msg->text;
			broadcastRaw(seat.first, protocol::ChatMessageMsg::opcode, writer.getData());
		} catch (const protocol::ProtocolError &e) {
			LogLine(LogLine::Level::Error) << "[chat] cannot relay a message of " << client.username << ": " << e.what();
		}
	}

	void NetServer::handleCheat(Seat seat, const std::vector<uint8_t> &payload)
	{
		std::optional<protocol::CheatSendMsg> msg = protocol::decode<protocol::CheatSendMsg>(protocol::OpCode::CheatSend, payload);
		if (!msg)
			return;

		ClientSession &client = **session(seat);
		// Checked here, from the account of the session: a client cannot claim to be an admin.
		if (!_accounts.isAdmin(client.username)) {
			protocol::BinaryWriter writer;
			protocol::ChatMessageMsg("", "cheats are only for the admin accounts").serialize(writer);
			sendRaw(seat, protocol::ChatMessageMsg::opcode, writer.getData());
			LogLine(LogLine::Level::Error) << "[cheat] refused for " << client.username << ": " << msg->text;
			return;
		}
		LogLine(LogLine::Level::Info) << "[cheat] room " << seat.first << " " << client.username << ": " << msg->text;
		NetEvent event = makeEvent(NetEvent::Type::Message, seat);
		event.opcode = protocol::OpCode::CheatSend;
		event.payload = payload;
		_events.push(std::move(event));
	}

	void NetServer::onReceive(const uint8_t *data, std::size_t size, const net::UdpSocket::Endpoint &from)
	{
		std::optional<protocol::Packet> parsedData = protocol::parsePacket(data, size);
		if (!parsedData)
			return;

		if (parsedData->first.opcode == protocol::OpCode::Connect) {
			try {
				protocol::BinaryReader reader(parsedData->second.data(), parsedData->second.size());
				protocol::ConnectMsg msg = protocol::ConnectMsg::deserialize(reader);
				reader.expectEnd();
				handleConnect(from, msg);
			} catch (const protocol::ProtocolError &) {
			}
			return;
		}
		// Asked from the room menu, before the client is seated.
		if (parsedData->first.opcode == protocol::OpCode::RoomListRequest) {
			sendRoomList(from);
			return;
		}
		// Shown in the menu after the login, or at the end of a game.
		if (parsedData->first.opcode == protocol::OpCode::ScoreboardRequest) {
			sendScoreboard(from);
			return;
		}
		if (parsedData->first.opcode == protocol::OpCode::Register
			|| parsedData->first.opcode == protocol::OpCode::Login) {
			handleAuth(from, parsedData->first.opcode, parsedData->second);
			return;
		}
		if (parsedData->first.opcode == protocol::OpCode::SettingsRequest
			|| parsedData->first.opcode == protocol::OpCode::SettingsSave) {
			handleSettings(from, parsedData->first.opcode, parsedData->second);
			return;
		}

		std::optional<Seat> seat = findPlayer(from);
		if (!seat)
			return;

		(*session(*seat))->lastSeen = std::chrono::steady_clock::now();
		(*session(*seat))->traffic.packetsReceived++;
		(*session(*seat))->traffic.bytesReceived += size;
		if (!allowPacket(**session(*seat)))
			return;
		if (!acceptSequence(**session(*seat), parsedData->first.sequence, parsedData->first.opcode))
			return;

		switch (parsedData->first.opcode) {
			case protocol::OpCode::Heartbeat:
				sendRaw(*seat, protocol::OpCode::Heartbeat, {});
				break;
			case protocol::OpCode::Disconnect:
				handleDisconnect(*seat, protocol::LeaveReason::Quit);
				break;
			case protocol::OpCode::Ack: {
				std::optional<protocol::AckMsg> ack = protocol::decode<protocol::AckMsg>(parsedData->first.opcode, parsedData->second);
				if (ack)
					(*session(*seat))->pending.acknowledge(ack->sequence);
				break;
			}
			case protocol::OpCode::ChatSend:
				handleChat(*seat, parsedData->second);
				break;
			case protocol::OpCode::CheatSend:
				handleCheat(*seat, parsedData->second);
				break;
			case protocol::OpCode::VoiceSend:
				handleVoice(*seat, parsedData->second);
				break;
			default: {
				NetEvent event = makeEvent(NetEvent::Type::Message, *seat);
				event.opcode = parsedData->first.opcode;
				event.payload = std::move(parsedData->second);
				_events.push(std::move(event));
				break;
			}
		}
	}

	NetEvent NetServer::makeEvent(NetEvent::Type type, Seat seat) const
	{
		NetEvent event;
		event.type = type;
		event.roomId = seat.first;
		event.generation = _rooms.at(seat.first).first;
		event.level = _roomLevels.at(seat.first);
		if (type == NetEvent::Type::Connected)
			event.rules = _roomRules.at(seat.first);
		event.playerId = seat.second;
		// Only for the logs of the room: not copied for every message.
		const std::optional<ClientSession> &client = _rooms.at(seat.first).second[seat.second];
		if (client && type != NetEvent::Type::Message)
			event.username = client->username;
		return event;
	}

	void NetServer::sendRoomList(const net::UdpSocket::Endpoint &to)
	{
		protocol::RoomListMsg list;

		for (const auto &[roomId, room] : _rooms) {
			auto players = std::count_if(room.second.begin(), room.second.end(),
				[](const std::optional<ClientSession> &player) { return player.has_value(); });
			list.rooms.push_back({roomId, static_cast<uint8_t>(players), _roomLevels.at(roomId),
				_ruleSet.presetByte(_roomRules.at(roomId))});
		}
		protocol::BinaryWriter writer;
		list.serialize(writer);
		sendPacket(to, 0, protocol::RoomListMsg::opcode, writer.getData());
	}

	void NetServer::sendScoreboard(const net::UdpSocket::Endpoint &to)
	{
		protocol::ScoreboardMsg board(_accounts.topScores(protocol::MAX_SCOREBOARD_ENTRIES));
		protocol::BinaryWriter writer;

		board.serialize(writer);
		sendPacket(to, 0, protocol::ScoreboardMsg::opcode, writer.getData());
	}

	std::optional<NetEvent> NetServer::poll()
	{
		return this->_events.tryPop();
	}

	// Relays 20 ms of voice to the other players of the room: not to the sender, not saved, not logged (50 per second).
	void NetServer::handleVoice(Seat seat, const std::vector<uint8_t> &payload)
	{
		std::optional<protocol::VoiceSendMsg> msg = protocol::decode<protocol::VoiceSendMsg>(protocol::OpCode::VoiceSend, payload);
		if (!msg)
			return;

		try {
			protocol::VoiceFrameMsg frame(seat.second, std::move(msg->data));
			protocol::BinaryWriter writer;
			frame.serialize(writer);
			for (uint8_t i = 0; i < protocol::MAX_PLAYERS; ++i) {
				if (i != seat.second)
					sendRaw(Seat{seat.first, i}, protocol::VoiceFrameMsg::opcode, writer.getData());
			}
		} catch (const protocol::ProtocolError &) {
		}
	}

	void NetServer::broadcastRaw(uint32_t roomId, protocol::OpCode opcode, const std::vector<uint8_t> &payload)
	{
		for (uint8_t i = 0; i < protocol::MAX_PLAYERS; i++)
			sendRaw(Seat{roomId, i}, opcode, payload);
	}

	void NetServer::handleDisconnect(Seat seat, protocol::LeaveReason reason)
	{
		std::optional<ClientSession> *client = session(seat);
		if (!client || !*client)
			return;

		auto login = findLogin((*client)->username);
		if (login != _tokens.end())
			_tokens.erase(login);

		const std::string username = (*client)->username;
		client->reset();

		NetEvent event = makeEvent(NetEvent::Type::Disconnected, seat);
		event.reason = reason;
		event.username = username;
		_events.push(std::move(event));

		const Room &room = _rooms.at(seat.first);
		bool empty = std::none_of(room.second.begin(), room.second.end(),
			[](const std::optional<ClientSession> &player) { return player.has_value(); });
		if (empty) {
			// Built before the erase: it carries the generation of the room.
			_events.push(makeEvent(NetEvent::Type::RoomClosed, seat));
			_rooms.erase(seat.first);
			_roomLevels.erase(seat.first);
			_roomRules.erase(seat.first);
			return;
		}

		protocol::PlayerLeftMsg mess;
		mess.playerId = seat.second;
		mess.reason = reason;

		protocol::BinaryWriter writer;
		mess.serialize(writer);
		broadcastRaw(seat.first, protocol::PlayerLeftMsg::opcode, writer.getData());
	}

	void NetServer::checkTimeouts()
	{
		auto now = std::chrono::steady_clock::now();
		std::vector<Seat> expired;

		// Collected first: handleDisconnect() may close a room while we iterate.
		for (const auto &[roomId, room] : this->_rooms) {
			for (std::size_t i = 0; i < room.second.size(); i++) {
				if (room.second[i] && now - room.second[i]->lastSeen > this->TIMEOUT)
					expired.push_back(Seat{roomId, static_cast<uint8_t>(i)});
			}
		}
		for (Seat seat : expired)
			handleDisconnect(seat, protocol::LeaveReason::Timeout);
		expireLogins();
	}

	// A client that logged in but never took a seat must not keep its username forever.
	void NetServer::expireLogins()
	{
		auto now = std::chrono::steady_clock::now();

		auto isSeated = [this](const std::string &username) {
			for (const auto &[roomId, room] : _rooms) {
				for (const std::optional<ClientSession> &player : room.second) {
					if (player && player->username == username)
						return true;
				}
			}
			return false;
		};
		for (auto login = _tokens.begin(); login != _tokens.end();) {
			if (now - login->second.loginTime > LOGIN_TIMEOUT && !isSeated(login->second.username))
				login = _tokens.erase(login);
			else
				++login;
		}
	}

	void NetServer::scheduleTimeoutCheck()
	{
		this->_timeoutTimer.expires_after(this->TIMEOUT_CHECK_INTERVAL);
		this->_timeoutTimer.async_wait([this](const asio::error_code &ec) {
			if (ec == asio::error::operation_aborted)
				return;
			checkTimeouts();
			scheduleTimeoutCheck();
		});
	}

	void NetServer::scheduleResend()
	{
		this->_resendTimer.expires_after(this->RESEND_INTERVAL);
		this->_resendTimer.async_wait([this](const asio::error_code &ec) {
			if (ec == asio::error::operation_aborted)
				return;
			resendPending();
			scheduleResend();
		});
	}

	void NetServer::resendPending()
	{
		auto now = std::chrono::steady_clock::now();
		std::vector<Seat> expired;

		// Collected first: handleDisconnect() may close a room while we iterate.
		for (auto &[roomId, room] : _rooms) {
			for (std::size_t i = 0; i < room.second.size(); i++) {
				std::optional<ClientSession> &client = room.second[i];
				if (!client)
					continue;

				const bool alive = client->pending.resendDue(now, RESEND_DELAY, MAX_RETRIES,
					[this, &client](const std::vector<uint8_t> &bytes) {
						_socket.sendTo(bytes, client->endpoint);
						client->traffic.packetsSent++;
						client->traffic.bytesSent += bytes.size();
					});
				if (!alive)
					expired.push_back(Seat{roomId, static_cast<uint8_t>(i)});
			}
		}
		for (Seat seat : expired)
			handleDisconnect(seat, protocol::LeaveReason::Timeout);
	}

	void NetServer::scheduleSample()
	{
		this->_sampleTimer.expires_after(this->SAMPLE_INTERVAL);
		this->_sampleTimer.async_wait([this](const asio::error_code &ec) {
			if (ec == asio::error::operation_aborted)
				return;
			sampleTraffic();
			scheduleSample();
		});
	}

	void NetServer::sampleTraffic()
	{
		auto now = std::chrono::steady_clock::now();
		double seconds = std::chrono::duration<double>(now - _lastSample).count();
		double elapsed = std::chrono::duration<double>(now - _statsStart).count();
		_lastSample = now;

		auto writeRow = [&](const std::string &who, const Traffic &current, const Traffic &last) {
			double outBytes = (current.bytesSent - last.bytesSent) / seconds;
			double outPackets = (current.packetsSent - last.packetsSent) / seconds;
			double inBytes = (current.bytesReceived - last.bytesReceived) / seconds;
			double inPackets = (current.packetsReceived - last.packetsReceived) / seconds;

			_statsFile << elapsed << ',' << who << ','
				<< outBytes << ',' << outBytes * 8 / 1000 << ',' << outPackets << ','
				<< inBytes << ',' << inBytes * 8 / 1000 << ',' << inPackets << '\n';
		};

		Traffic total;
		total.packetsSent = _socket.packetsSent();
		total.bytesSent = _socket.bytesSent();
		total.packetsReceived = _socket.packetsReceived();
		total.bytesReceived = _socket.bytesReceived();

		if (!_rooms.empty())
			writeRow("total", total, _lastTotal);
		_lastTotal = total;

		for (auto &[roomId, room] : _rooms) {
			for (std::size_t i = 0; i < room.second.size(); i++) {
				std::optional<ClientSession> &client = room.second[i];
				if (!client)
					continue;
				writeRow("room" + std::to_string(roomId) + "_seat" + std::to_string(i), client->traffic, client->lastSample);
				client->lastSample = client->traffic;
			}
		}
		_statsFile.flush();
	}

	void NetServer::postSend(uint32_t roomId, uint32_t generation, std::optional<uint8_t> playerId, protocol::OpCode opcode, std::vector<uint8_t> payload)
	{
		asio::post(_ctx, [this, roomId, generation, playerId, opcode, payload = std::move(payload)]() {
			auto room = _rooms.find(roomId);
			if (room == _rooms.end() || room->second.first != generation)
				return;
			if (playerId)
				sendRaw(Seat{roomId, *playerId}, opcode, payload);
			else
				broadcastRaw(roomId, opcode, payload);
		});
	}

	void NetServer::showStats() const
	{
		uint64_t packetsSent = _socket.packetsSent();
		uint64_t bytesSent = _socket.bytesSent();
		uint64_t packetsReceived = _socket.packetsReceived();
		uint64_t bytesReceived = _socket.bytesReceived();

		LogLine() << "[server] Stats: "
			<< packetsSent << " packets sent, "
			<< bytesSent << " bytes sent, "
			<< packetsReceived << " packets received, "
			<< bytesReceived << " bytes received.";

		uint64_t averagePacketSizeSent = 0;
		if (packetsSent > 0)
			averagePacketSizeSent = bytesSent / packetsSent;

		uint64_t averagePacketSizeReceived = 0;
		if (packetsReceived > 0)
			averagePacketSizeReceived = bytesReceived / packetsReceived;

		LogLine() << "[server] Average packet size: "
			<< averagePacketSizeSent << " bytes sent, "
			<< averagePacketSizeReceived << " bytes received.";
	}

	void NetServer::showStats(const std::string &username)
	{
		asio::post(_ctx, [this, username]() {
			auto now = std::chrono::steady_clock::now();

			for (const auto &[roomId, room] : _rooms) {
				for (std::size_t i = 0; i < room.second.size(); i++) {
					const std::optional<ClientSession> &client = room.second[i];
					if (!client || client->username != username)
						continue;

					const Traffic &traffic = client->traffic;
					double seconds = std::chrono::duration<double>(now - client->connectedAt).count();
					double lastSeen = std::chrono::duration<double>(now - client->lastSeen).count();

					LogLine() << "[admin] " << username << " : room " << roomId << " seat " << i
						<< " (" << client->endpoint.address().to_string() << ":" << client->endpoint.port() << ")\n"
						<< "  connected for " << seconds << " s, last seen " << lastSeen << " s ago\n"
						<< "  sent: " << traffic.packetsSent << " packets, " << traffic.bytesSent << " bytes, "
						<< traffic.bytesSent / seconds << " B/s, " << traffic.bytesSent * 8 / seconds / 1000 << " kbit/s, "
						<< traffic.packetsSent / seconds << " packets/s\n"
						<< "  received: " << traffic.packetsReceived << " packets, " << traffic.bytesReceived << " bytes, "
						<< traffic.bytesReceived / seconds << " B/s, " << traffic.bytesReceived * 8 / seconds / 1000 << " kbit/s, "
						<< traffic.packetsReceived / seconds << " packets/s\n"
						<< "  waiting for an ack: " << client->pending.pending() << " packets";
					return;
				}
			}
			LogLine() << "[admin] no connected player named " << username;
		});
	}

	void NetServer::printRooms()
	{
		asio::post(_ctx, [this]() {
			if (_rooms.empty()) {
				LogLine() << "[admin] no open room";
				return;
			}
			for (const auto &[roomId, room] : _rooms) {
				auto players = std::count_if(room.second.begin(), room.second.end(),
					[](const std::optional<ClientSession> &player) { return player.has_value(); });
				LogLine() << "[admin] room " << roomId << " : " << players
					<< "/" << static_cast<int>(protocol::MAX_PLAYERS) << " players, level "
					<< static_cast<int>(_roomLevels.at(roomId)) + 1 << ", rules " << _ruleSet.describe(_roomRules.at(roomId));
			}
		});
	}

	void NetServer::printPlayers()
	{
		asio::post(_ctx, [this]() {
			if (_rooms.empty()) {
				LogLine() << "[admin] no connected player";
				return;
			}
			for (const auto &[roomId, room] : _rooms) {
				for (std::size_t i = 0; i < room.second.size(); ++i) {
					if (!room.second[i])
						continue;
					const net::UdpSocket::Endpoint &endpoint = room.second[i]->endpoint;
					LogLine() << "[admin] room " << roomId << " seat " << i << " : "
						<< room.second[i]->username << " (" << endpoint.address().to_string() << ":" << endpoint.port() << ")";
				}
			}
		});
	}

	std::vector<NetServer::Seat> NetServer::findSeats(const std::string &username) const
	{
		std::vector<Seat> seats;

		for (const auto &[roomId, room] : _rooms) {
			for (std::size_t i = 0; i < room.second.size(); ++i) {
				if (room.second[i] && room.second[i]->username == username)
					seats.push_back(Seat{roomId, static_cast<uint8_t>(i)});
			}
		}
		return seats;
	}

	// Out of the session (sequence 0): the seat is freed right after.
	void NetServer::notifyKicked(Seat seat, protocol::KickReason reason)
	{
		std::optional<ClientSession> *client = session(seat);
		if (!client || !*client)
			return;

		protocol::KickedMsg msg(reason);
		protocol::BinaryWriter writer;
		msg.serialize(writer);
		for (int i = 0; i < KICK_NOTICE_COPIES; ++i)
			sendPacket((*client)->endpoint, 0, protocol::KickedMsg::opcode, writer.getData());
	}

	void NetServer::setRoomLevel(uint32_t roomId, uint32_t generation, uint8_t level)
	{
		asio::post(_ctx, [this, roomId, generation, level]() {
			auto room = _rooms.find(roomId);
			if (room == _rooms.end() || room->second.first != generation)
				return;
			_roomLevels[roomId] = level;
			protocol::BinaryWriter writer;
			protocol::LevelChangeMsg(level).serialize(writer);
			broadcastRaw(roomId, protocol::LevelChangeMsg::opcode, writer.getData());
		});
	}

	void NetServer::finishRoom(uint32_t roomId, uint32_t generation)
	{
		asio::post(_ctx, [this, roomId, generation]() {
			auto room = _rooms.find(roomId);
			if (room == _rooms.end() || room->second.first != generation)
				return;
			std::vector<Seat> seats;
			for (std::size_t i = 0; i < room->second.second.size(); ++i)
				if (room->second.second[i])
					seats.push_back(Seat{roomId, static_cast<uint8_t>(i)});
			// Collected first: the last departure closes the room.
			for (Seat seat : seats) {
				notifyKicked(seat, protocol::KickReason::Finished);
				handleDisconnect(seat, protocol::LeaveReason::Quit);
			}
			LogLine() << "[room " << roomId << "] game won";
		});
	}

	void NetServer::kick(const std::string &username)
	{
		asio::post(_ctx, [this, username]() {
			std::vector<Seat> seats = findSeats(username);

			if (seats.empty()) {
				LogLine() << "[admin] no connected player named " << username;
				return;
			}
			for (Seat seat : seats) {
				notifyKicked(seat, protocol::KickReason::Kicked);
				handleDisconnect(seat, protocol::LeaveReason::Quit);
			}
			LogLine() << "[admin] kicked " << username;
		});
	}

	void NetServer::ban(const std::string &username)
	{
		asio::post(_ctx, [this, username]() {
			if (!_accounts.ban(username)) {
				LogLine() << "[admin] no account named " << username;
				return;
			}
			for (Seat seat : findSeats(username)) {
				notifyKicked(seat, protocol::KickReason::Banned);
				handleDisconnect(seat, protocol::LeaveReason::Quit);
			}

			auto login = findLogin(username);
			if (login != _tokens.end())
				_tokens.erase(login);
			LogLine() << "[admin] banned " << username;
		});
	}

	void NetServer::unban(const std::string &username)
	{
		asio::post(_ctx, [this, username]() {
			if (!_accounts.unban(username)) {
				LogLine() << "[admin] no account named " << username;
				return;
			}
			LogLine() << "[admin] unbanned " << username;
		});
	}

	void NetServer::say(const std::string &text)
	{
		asio::post(_ctx, [this, text]() {
			if (!protocol::isValidChatText(text)) {
				LogLine() << "[admin] invalid message: 1 to " << protocol::MAX_CHAT_LENGTH
					<< " printable ASCII characters (no accents)";
				return;
			}
			protocol::ChatMessageMsg chat("", text);
			protocol::BinaryWriter writer;
			chat.serialize(writer);
			LogLine(LogLine::Level::Info) << "[chat] server: " << text;
			for (const auto &[roomId, room] : _rooms)
				broadcastRaw(roomId, protocol::ChatMessageMsg::opcode, writer.getData());
		});
	}

	void NetServer::printScores()
	{
		asio::post(_ctx, [this]() {
			std::vector<std::pair<std::string, uint32_t>> scores = _accounts.topScores(protocol::MAX_SCOREBOARD_ENTRIES);

			if (scores.empty()) {
				LogLine() << "[admin] no score yet";
				return;
			}
			for (std::size_t i = 0; i < scores.size(); ++i)
				LogLine() << "[admin] " << i + 1 << ". " << scores[i].first << " : " << scores[i].second;
		});
	}

	void NetServer::submitScore(const std::string &username, uint32_t score)
	{
		asio::post(_ctx, [this, username, score]() {
			if (!_accounts.submitScore(username, score))
				return;
			// Only the room the player is still in: after a disconnection, nobody is told.
			const std::string text = username + ": new record " + std::to_string(score) + "!";
			protocol::ChatMessageMsg chat("", text);
			protocol::BinaryWriter writer;
			chat.serialize(writer);
			for (Seat seat : findSeats(username))
				broadcastRaw(seat.first, protocol::ChatMessageMsg::opcode, writer.getData());
			LogLine(LogLine::Level::Info) << "[chat] server: " << text;
		});
	}
}
