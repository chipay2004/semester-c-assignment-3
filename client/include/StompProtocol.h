#pragma once
#include <vector>
#include "../include/ConnectionHandler.h"
#include "Commands.h"
#include "User.h"
using namespace std;
class StompProtocol
{
private:
std::vector<User> avtive_users;
string handleConnect(string user, string passcode);
bool handleDisconnect();
// we should handle each command... -- Ori this comment is for u

public:
string createMsg(string message);
bool handleMsg(string msg);

};
