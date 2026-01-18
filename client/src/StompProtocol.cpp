#include "StompProtocol.h"

string StompProtocol::createMsg(string message)
{
    return string();
}

string StompProtocol::handleConnect(string user, string passcode)
{
    string toRet = "";
    // need to add some if's....
    toRet += CLIENT_CONNECT +"\naccept-version:1.2\nhost:stomp.cs.bgu.ac.il\nlogin:" + user +"\npasscode:" +passcode+"\n\n\u0000";
    
    return toRet;
    
}
