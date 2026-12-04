/*
** R-Type
** File description:
** test_auth_admin
*/

// AuthResultMsg carries the admin flag of the account from the server to the client.
#include "protocol/Messages.hpp"
#include "TestUtils.hpp"

using namespace rtype::protocol;

static std::vector<uint8_t> encode(const AuthResultMsg &msg)
{
    BinaryWriter writer;

    msg.serialize(writer);
    return writer.getData();
}

int main()
{
    AuthResultMsg admin(AuthResult::Ok);
    AuthResultMsg user(AuthResult::Ok);

    admin.token = user.token = 42;
    admin.admin = true;

    auto a = decode<AuthResultMsg>(OpCode::AuthResult, encode(admin));
    auto u = decode<AuthResultMsg>(OpCode::AuthResult, encode(user));

    CHECK(a && a->admin && a->token == 42);
    CHECK(u && !u->admin && u->token == 42);

    // A flag that is not 0 or 1, and a message cut before it, are refused.
    std::vector<uint8_t> bad = encode(admin);

    bad.back() = 2;
    CHECK(!decode<AuthResultMsg>(OpCode::AuthResult, bad));
    bad = encode(admin);
    bad.pop_back();
    CHECK(!decode<AuthResultMsg>(OpCode::AuthResult, bad));
    return TEST_MAIN_END();
}
