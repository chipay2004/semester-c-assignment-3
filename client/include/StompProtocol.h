#pragma once

#include "../include/ConnectionHandler.h"
#include "../include/event.h"
#include <string>
#include <vector>
#include <map>
#include <mutex>


// TODO: implement the StompProtocol class
class StompProtocol {
private:
    bool shouldTerminateFlag;
    bool isConnected;
    int subscriptionIdGlobalCounter;
    int receiptIdGlobalCounter;
    std::string currentUser;
    std::map<std::string, int> topicToSubscriptionId; 
    std::map<int, std::string> receiptIdToAction;
    std::map<std::string, std::map<std::string, std::vector<Event>>> eventsHistory;
    std::mutex lock;

public:
    StompProtocol();
    std::string processKeyboardCommand(const std::string& commandLine);
    bool processServerResponse(std::string& serverFrame);
    bool shouldTerminate();
    void setConnected(bool status);
};