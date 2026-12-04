/*
** NetClient
** File description:
** NetClient
*/

#include "NetClient.hpp"
#include "../../../shared/protocol/ProtocolError.hpp"

namespace rtype::client {

    NetClient::NetClient() : _socket(_ctx, 0), _timer(_ctx)
    {
    }

    NetClient::~NetClient()
    {
        disconnect();
    }

    bool NetClient::resolve(const std::string &host, uint16_t port)
    {
        asio::ip::udp::resolver resolver(_ctx);
        asio::error_code ec;
        auto results = resolver.resolve(asio::ip::udp::v4(), host, std::to_string(port), ec);
        if (ec || results.empty()) {
            std::cerr << "Cannot resolve " << host << ":" << port;
            if (ec)
                std::cerr << " : " << ec.message();
            std::cerr << std::endl;
            return false;
        }
        _server = results.begin()->endpoint();
        return true;
    }

    void NetClient::startThread()
    {
        _ctx.restart();
        _socket.startReceive(
            [this](const uint8_t *data, std::size_t size, const net::UdpSocket::Endpoint &from) {
                onReceive(data, size, from);
            });
        scheduleTick();

        _thread = std::thread([this]() {
            _ctx.run();
        });
    }

    void NetClient::setCredentials(const std::string &username, const std::string &password, bool registerAccount)
    {
        _username = username;
        _password = password;
        _registerAccount = registerAccount;
    }

    void NetClient::connect(const std::string &host, uint16_t port, uint32_t roomId, uint8_t level, std::vector<uint16_t> rules)
    {
        if (_thread.joinable())
            return;

        if (!resolve(host, port)) {
            _state = State::Disconnected;
            return;
        }

        _state = State::Authenticating;
        _loginOnly = false;
        _browsing = false;
        _playerId = -1;
        _joinedRoom = -1;
        _joinedLevel = -1;
        _refuseReason = -1;
        _authError = -1;
        _admin = false;
        _kickReason = -1;
        _token = 0;
        _roomId = roomId;
        _level = level;
        _rules = std::move(rules);
        _connectAttempts = 0;
        _received.reset();
        _handledReliable.clear();
        _lastReceived = std::chrono::steady_clock::now();
        // Messages of the previous game not read before leaving it: their server ticks would
        // set the clock of the new game ahead of its own, and every update would look late.
        while (_messages.tryPop())
            ;

        // Sent before the thread starts: nobody else touches the socket yet.
        sendAuth();

        startThread();
    }

    void NetClient::login(const std::string &host, uint16_t port)
    {
        if (_thread.joinable())
            return;

        _authError = -1;
        _refuseReason = -1;
        if (!resolve(host, port)) {
            _state = State::Disconnected;
            return;
        }
        _state = State::Authenticating;
        _loginOnly = true;
        _browsing = false;
        _token = 0;
        _connectAttempts = 0;

        sendAuth();
        startThread();
    }

    void NetClient::sendAuth()
    {
        protocol::BinaryWriter writer;

        try {
            if (_registerAccount)
                protocol::RegisterMsg(_username, _password).serialize(writer);
            else
                protocol::LoginMsg(_username, _password).serialize(writer);
        } catch (const protocol::ProtocolError &) {
            // Refused by serialize(): the server would drop it without an answer.
            _authError = static_cast<int>(protocol::AuthResult::InvalidName);
            _state = State::Disconnected;
            return;
        }
        sendRaw(_registerAccount ? protocol::RegisterMsg::opcode : protocol::LoginMsg::opcode, writer.getData());
        _connectAttempts++;
    }

    bool NetClient::sendChat(const std::string &text)
    {
        if (_state != State::Connected || !protocol::isValidChatText(text))
            return false;
        send(protocol::ChatSendMsg(text));
        return true;
    }

    bool NetClient::sendVoice(const std::vector<uint8_t> &data)
    {
        if (_state != State::Connected || data.empty() || data.size() > protocol::MAX_VOICE_BYTES)
            return false;
        send(protocol::VoiceSendMsg(data));
        return true;
    }

    bool NetClient::sendCheat(const std::string &text)
    {
        if (_state != State::Connected || !protocol::isValidChatText(text))
            return false;
        send(protocol::CheatSendMsg(text));
        return true;
    }

    void NetClient::sendConnect()
    {
        protocol::ConnectMsg msg(_roomId, _level, _rules);
        protocol::BinaryWriter writer;

        msg.token = _token;
        msg.serialize(writer);
        sendRaw(protocol::ConnectMsg::opcode, writer.getData());
        _connectAttempts++;
    }

    void NetClient::handleAuthResult(const protocol::AuthResultMsg &msg)
    {
        if (msg.result == protocol::AuthResult::Ok) {
            // The account exists now: the next connect() logs in.
            _registerAccount = false;
            _token = msg.token;
            _admin = msg.admin;
            _connectAttempts = 0;
            if (_loginOnly) {
                _state = State::LoggedIn;
                return;
            }
            sendConnect();
            _state = State::Connecting;
            return;
        }
        // Our first Register created the account but its answer was lost: log in instead.
        if (_registerAccount && msg.result == protocol::AuthResult::NameTaken && _connectAttempts > 1) {
            _registerAccount = false;
            _connectAttempts = 0;
            sendAuth();
            return;
        }
        // Set before the state: whoever sees Disconnected also sees the reason.
        _authError = static_cast<int>(msg.result);
        _state = State::Disconnected;
    }

    bool NetClient::browse(const std::string &host, uint16_t port)
    {
        if (_thread.joinable())
            return true;
        if (!resolve(host, port))
            return false;

        _state = State::Disconnected;
        _browsing = true;
        // Drop the lists of a previous browse.
        while (_roomLists.tryPop())
            ;

        sendRoomListRequest();
        startThread();
        return true;
    }

    void NetClient::sendRoomListRequest()
    {
        protocol::RoomListRequestMsg msg;
        protocol::BinaryWriter writer;
        msg.serialize(writer);
        sendRaw(protocol::RoomListRequestMsg::opcode, writer.getData());
    }

    void NetClient::sendRaw(protocol::OpCode opcode, const std::vector<uint8_t> &payload)
    {
        try {
            std::vector<uint8_t> packet = protocol::buildPacket(opcode, _sequence, payload);
            _sequence++;
            _socket.sendTo(packet, _server);
            _lastSent = std::chrono::steady_clock::now();
        } catch (const protocol::ProtocolError &) {
        }
    }

    void NetClient::disconnect()
    {
        if (!_thread.joinable()) {
            return;
        }

        _ctx.stop();
        _thread.join();
        // Otherwise the receive of this session stays pending next to the one of the
        // next connect()/browse(): both write into the same buffer and packets get lost.
        _socket.cancel();

        if (_state == State::Connected) {
            protocol::DisconnectMsg msg;
            protocol::BinaryWriter writer;
            msg.serialize(writer);
            sendRaw(protocol::DisconnectMsg::opcode, writer.getData());
        }
        _state = State::Disconnected;
        _browsing = false;
        _playerId = -1;
    }

    NetClient::State NetClient::getState() const
    {
        return _state;
    }

    std::optional<uint8_t> NetClient::getPlayerId() const
    {
        int p_didi = this->_playerId;

        if (p_didi == -1) {
            return std::nullopt;
        } else {
            return static_cast<uint8_t>(p_didi);
        }
    }

    std::optional<uint32_t> NetClient::getRoomId() const
    {
        int64_t room = _joinedRoom;

        if (room == -1)
            return std::nullopt;
        return static_cast<uint32_t>(room);
    }

    std::optional<uint8_t> NetClient::getLevel() const
    {
        int level = _joinedLevel;

        if (level == -1)
            return std::nullopt;
        return static_cast<uint8_t>(level);
    }

    std::optional<protocol::RefuseReason> NetClient::getRefuseReason() const
    {
        int reason = _refuseReason;

        if (reason == -1)
            return std::nullopt;
        return static_cast<protocol::RefuseReason>(reason);
    }

    std::optional<protocol::AuthResult> NetClient::getAuthError() const
    {
        int error = _authError;

        if (error == -1)
            return std::nullopt;
        return static_cast<protocol::AuthResult>(error);
    }

    std::optional<protocol::KickReason> NetClient::getKickReason() const
    {
        int reason = _kickReason;

        if (reason == -1)
            return std::nullopt;
        return static_cast<protocol::KickReason>(reason);
    }

    std::optional<ServerMessage> NetClient::poll()
    {
        return this->_messages.tryPop();
    }

    std::optional<protocol::RoomListMsg> NetClient::pollRoomList()
    {
        return _roomLists.tryPop();
    }

    bool NetClient::requestScoreboard()
    {
        if (!_thread.joinable())
            return false;
        postSend(protocol::ScoreboardRequestMsg::opcode, {});
        return true;
    }

    std::optional<protocol::ScoreboardMsg> NetClient::pollScoreboard()
    {
        return _scoreboards.tryPop();
    }

    void NetClient::requestSettings()
    {
        // Posted even while the thread is stopped: the io_context keeps it for the next run().
        asio::post(_ctx, [this]() {
            _settingsToSave.reset();
            _settingsPending = true;
            _settingsAttempts = 0;
            sendSettings();
        });
    }

    bool NetClient::saveSettings(const protocol::Settings &settings)
    {
        if (!protocol::isValidSettings(settings))
            return false;
        asio::post(_ctx, [this, settings]() {
            _settingsToSave = settings;
            _settingsPending = true;
            _settingsAttempts = 0;
            sendSettings();
        });
        return true;
    }

    std::optional<protocol::SettingsMsg> NetClient::pollSettings()
    {
        return _settings.tryPop();
    }

    void NetClient::sendSettings()
    {
        // No login, or connect() asks for a new token: the server would drop it.
        if (_token == 0 || _settingsAttempts >= MAX_SETTINGS_ATTEMPTS) {
            _settingsPending = false;
            return;
        }

        protocol::BinaryWriter writer;
        if (_settingsToSave)
            protocol::SettingsSaveMsg(_token, *_settingsToSave).serialize(writer);
        else
            protocol::SettingsRequestMsg(_token).serialize(writer);
        sendRaw(_settingsToSave ? protocol::SettingsSaveMsg::opcode : protocol::SettingsRequestMsg::opcode, writer.getData());
        _settingsAttempts++;
        _settingsLastSent = std::chrono::steady_clock::now();
    }

    void NetClient::postSend(protocol::OpCode opcode, std::vector<uint8_t> payload)
    {
        asio::post(_ctx, [this, opcode, payload = std::move(payload)]() {
			sendRaw(opcode, payload);
		});
    }

    void NetClient::onReceive(const uint8_t *data, std::size_t size, const net::UdpSocket::Endpoint &from)
    {
        if (from != _server)
            return;

        std::optional<protocol::Packet> packet = protocol::parsePacket(data, size);
        if (!packet)
            return;

        _lastReceived = std::chrono::steady_clock::now();

        const protocol::OpCode opcode = packet->first.opcode;
        const uint32_t sequence = packet->first.sequence;

        bool outOfSession = (opcode == protocol::OpCode::ConnectAck
            || opcode == protocol::OpCode::ConnectRefused
            || opcode == protocol::OpCode::RoomList
            || opcode == protocol::OpCode::Scoreboard
            || opcode == protocol::OpCode::Settings
            || opcode == protocol::OpCode::AuthResult
            || opcode == protocol::OpCode::Kicked);

        if (!outOfSession) {
            if (_state != State::Connected)
                return;
            if (protocol::isReliable(opcode)) {
                sendAck(sequence);
                if (!_handledReliable.firstTime(sequence))
                    return;
            }
            if (!acceptSequence(sequence, opcode))
                return;
        }

        switch (packet->first.opcode) {
            case protocol::OpCode::ConnectAck: {
                // Only while connecting: a late ack must not seat a browsing client.
                if (_state != State::Connecting)
                    break;

                std::optional<protocol::ConnectAckMsg> ack = protocol::decode<protocol::ConnectAckMsg>(packet->first.opcode, packet->second);
                if (!ack)
                    break;

                std::cout << "[client] joined room " << ack->roomId << " as player "
                    << static_cast<int>(ack->playerId) << std::endl;
                _playerId = ack->playerId;
                _joinedRoom = ack->roomId;
                _joinedLevel = ack->level;
                _received.start(sequence);
                _state = State::Connected;
                break;
            }
            case protocol::OpCode::ConnectRefused: {
                if (_state != State::Connecting)
                    break;

                std::optional<protocol::ConnectRefusedMsg> refused = protocol::decode<protocol::ConnectRefusedMsg>(packet->first.opcode, packet->second);
                if (!refused)
                    break;

                // Set before the state: whoever sees Disconnected also sees the reason.
                _refuseReason = static_cast<int>(refused->reason);
                _state = State::Disconnected;
                break;
            }
            case protocol::OpCode::AuthResult: {
                // Only while logging in: an answer to a resent login may come after the first one.
                if (_state != State::Authenticating)
                    break;

                if (std::optional<protocol::AuthResultMsg> result = protocol::decode<protocol::AuthResultMsg>(packet->first.opcode, packet->second))
                    handleAuthResult(*result);
                break;
            }
            case protocol::OpCode::Kicked: {
                // The server sends it several times: only the first one counts.
                if (_state != State::Connected)
                    break;

                std::optional<protocol::KickedMsg> kicked = protocol::decode<protocol::KickedMsg>(packet->first.opcode, packet->second);
                if (!kicked)
                    break;

                // Set before the state: whoever sees Disconnected also sees the reason.
                _kickReason = static_cast<int>(kicked->reason);
                _playerId = -1;
                _state = State::Disconnected;
                break;
            }
            case protocol::OpCode::RoomList: {
                if (!_browsing)
                    break;

                if (std::optional<protocol::RoomListMsg> list = protocol::decode<protocol::RoomListMsg>(packet->first.opcode, packet->second))
                    _roomLists.push(std::move(*list));
                break;
            }
            case protocol::OpCode::Scoreboard: {
                if (std::optional<protocol::ScoreboardMsg> board = protocol::decode<protocol::ScoreboardMsg>(packet->first.opcode, packet->second))
                    _scoreboards.push(std::move(*board));
                break;
            }
            case protocol::OpCode::Settings: {
                if (!_settingsPending)
                    break;

                std::optional<protocol::SettingsMsg> settings = protocol::decode<protocol::SettingsMsg>(packet->first.opcode, packet->second);
                if (!settings)
                    break;
                // A late answer to an earlier request must not undo the save we wait for.
                if (_settingsToSave && settings->settings != _settingsToSave)
                    break;

                _settingsPending = false;
                _settings.push(std::move(*settings));
                break;
            }
            case protocol::OpCode::Heartbeat:
                break;
            default: {
                if (_state != State::Connected)
                    break;

                _messages.push(ServerMessage{packet->first.opcode, std::move(packet->second)});
                break;
            }
        }
    }

    void NetClient::scheduleTick()
    {
        _timer.expires_after(TICK_INTERVAL);
        _timer.async_wait([this](const asio::error_code &ec) {
            if (ec == asio::error::operation_aborted)
                return;
            tick();
            scheduleTick();
        });
    }

    void NetClient::tick()
    {
        auto now = std::chrono::steady_clock::now();

        // In any state: asked from the menu as well as from the pause screen.
        if (_settingsPending && now - _settingsLastSent >= SETTINGS_RETRY_INTERVAL)
            sendSettings();

        switch (_state.load()) {
            case State::Authenticating:
                if (now - _lastSent < CONNECT_RETRY_INTERVAL)
                    break;
                if (_connectAttempts >= MAX_CONNECT_ATTEMPTS) {
                    _state = State::Disconnected;
                    break;
                }
                sendAuth();
                break;
            case State::Connecting:
                if (now - _lastSent < CONNECT_RETRY_INTERVAL)
                    break;
                if (_connectAttempts >= MAX_CONNECT_ATTEMPTS) {
                    _state = State::Disconnected;
                    break;
                }
                sendConnect();
                break;
            case State::Connected: {
                if (now - _lastReceived > SERVER_TIMEOUT) {
                    _playerId = -1;
                    _state = State::Disconnected;
                    break;
                }
                _handledReliable.prune(_received.last());
                if (now - _lastSent >= HEARTBEAT_INTERVAL) {
                    protocol::HeartbeatMsg msg;
                    protocol::BinaryWriter writer;
                    msg.serialize(writer);
                    sendRaw(protocol::HeartbeatMsg::opcode, writer.getData());
                }
                break;
            }
            case State::LoggedIn:
                break;
            case State::Disconnected:
                if (_browsing && now - _lastSent >= ROOM_LIST_INTERVAL)
                    sendRoomListRequest();
                break;
        }
    }

    bool NetClient::acceptSequence(uint32_t sequence, protocol::OpCode opcode)
    {
        // States replaced by the next one: an older one arriving late would undo it.
        const bool keepOlder = opcode != protocol::OpCode::EntityUpdate && opcode != protocol::OpCode::Heartbeat
            && opcode != protocol::OpCode::GameStatus && opcode != protocol::OpCode::VoiceFrame;

        return _received.accept(sequence, keepOlder);
    }

    void NetClient::sendAck(uint32_t sequence)
    {
        protocol::AckMsg ack(sequence);
        protocol::BinaryWriter writer;
        ack.serialize(writer);
        sendRaw(protocol::AckMsg::opcode, writer.getData());
    }
}
