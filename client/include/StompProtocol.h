#pragma once

#include "../include/ConnectionHandler.h"
#include "Commands.h"
using namespace std;
class StompProtocol
{
private:
bool handleConnect(string user, string passcode);
bool handleDisconnect();
// we should handle each command... -- Ori this comment is for u

public:
string createMsg(string message);
bool handleMsg(string msg);

};
