#include <iostream>
#include <sstream>
#include <fstream>
#include <string>
#include <map>
#include <algorithm>
#include "../include/event.h"

#include "../include/Commands.h"
#include "../include/StompProtocol.h"


StompProtocol::StompProtocol() :
    shouldTerminateFlag(false),
    isConnected(false),
    subscriptionIdGlobalCounter(0),
    receiptIdGlobalCounter(0),
    currentUser(""),
    topicToSubscriptionId(),
    receiptIdToAction(),
    eventsHistory(),
    lock()
    {
}

std::string StompProtocol::processKeyboardCommand(const std::string& commandLine) {
    std::stringstream ss(commandLine);
    std::string command;
    ss >> command;
    if (command == "login") {
        std::lock_guard<std::mutex> locker(lock);
        if (isConnected) {
            std::cout << "The client is already logged in, log out before trying again" << std::endl;
            return "";
        }

        std::string hostPort, username, password;
        ss >> hostPort >> username >> password;
        currentUser = username;

        std::string frame = "CONNECT\n";
        frame += "accept-version:1.2\n";
        frame += "host:stomp.cs.bgu.ac.il\n"; 
        frame += "login:" + username + "\n";
        frame += "passcode:" + password + "\n";
        frame += "\n"; 
        frame += '\0';
        return frame;
    }

    // ==========================================================
    // 2. JOIN
    // ==========================================================
   else if (command == "join") {
        std::string gameName;
        ss >> gameName;
        std::lock_guard<std::mutex> locker(lock);

        int subId = subscriptionIdGlobalCounter;
        subscriptionIdGlobalCounter++;
        topicToSubscriptionId[gameName] = subId;

        int receiptId = receiptIdGlobalCounter;
        receiptIdGlobalCounter++;
        receiptIdToAction[receiptId] = "Joined channel " + gameName;

        std::string frame = std::string(CLIENT_SUBSCRIBE) + "\n";
        frame += "destination:/" + gameName + "\n";
        frame += "id:" + std::to_string(subId) + "\n";
        frame += "receipt:" + std::to_string(receiptId) + "\n";
        frame += "\n";
        frame += '\0';

        return frame;
    }

    // ==========================================================
    // 3. EXIT
    // ==========================================================
    else if (command == "exit") {
        std::string gameName;
        ss >> gameName;
        std::lock_guard<std::mutex> locker(lock);

        if (topicToSubscriptionId.count(gameName) == 0) {
            std::cout << "Error: You are not subscribed to channel " << gameName << std::endl;
            return "";
        }

        int subId = topicToSubscriptionId[gameName];
        int receiptId = receiptIdGlobalCounter;
        receiptIdGlobalCounter++;

        receiptIdToAction[receiptId] = "Exited channel " + gameName;
        topicToSubscriptionId.erase(gameName);

        std::string frame = std::string(CLIENT_UNSUBSCRIBE) + "\n";
        frame += "id:" + std::to_string(subId) + "\n";
        frame += "receipt:" + std::to_string(receiptId) + "\n";
        frame += "\n";
        frame += '\0';

        return frame;
    }

    // ==========================================================
    // 4. REPORT
    // ==========================================================
    else if (command == "report") {
        std::string jsonFile;
        ss >> jsonFile;

        names_and_events parsedData;
        try {
            parsedData = parseEventsFile(jsonFile); // Function from event.h
        } catch (...) {
            std::cout << "Error: Could not parse file " << jsonFile << std::endl;
            return "";
        }

        std::string gameName = parsedData.team_a_name + "_" + parsedData.team_b_name;

        // 2. Iterate through events and build frames
        std::string totalFrames = ""; // We will concatenate all frames here

        for (const Event& event : parsedData.events) {
            // A. Store event in history (Crucial for Summary command later!)
            eventsHistory[gameName][currentUser].push_back(event);

            // B. Build the SEND frame
            // Format:
            // SEND
            // destination:/{game_name}
            //
            // user:{current_user}
            // team a:{team_a}
            // ... (body) ...
            // ^@

            std::string frame = std::string(CLIENT_SEND) + "\n";
            frame += "destination:/" + gameName + "\n";
            frame += "filename:" + jsonFile + "\n";
            frame += "\n"; // End of headers
            
            // Body Construction
            frame += "user:" + currentUser + "\n";
            frame += "team a:" + parsedData.team_a_name + "\n";
            frame += "team b:" + parsedData.team_b_name + "\n";
            frame += "event name:" + event.get_name() + "\n";
            frame += "time:" + std::to_string(event.get_time()) + "\n";
            
            frame += "general game updates:\n";
            for (auto const& [key, val] : event.get_game_updates()) {
                frame += key + ":" + val + "\n";
            }
            
            frame += "team a updates:\n";
            for (auto const& [key, val] : event.get_team_a_updates()) {
                frame += key + ":" + val + "\n";
            }
            
            frame += "team b updates:\n";
            for (auto const& [key, val] : event.get_team_b_updates()) {
                frame += key + ":" + val + "\n";
            }
            
            frame += "description:\n" + event.get_discription() + "\n";
            
            // End of Frame
            frame += '\0';

            // Add this frame to our big "batch" string
            totalFrames += frame;
        }

        return totalFrames;
    }

    // ==========================================================
    // 5. LOGOUT
    // ==========================================================
    else if (command == "logout") {
        std::lock_guard<std::mutex> locker(lock);
        int receiptId = receiptIdGlobalCounter;
        receiptIdGlobalCounter++;

        receiptIdToAction[receiptId] = "logout";

        std::string frame = std::string(CLIENT_DISCONNECT) + "\n";
        frame += "receipt:" + std::to_string(receiptId) + "\n";
        frame += "\n";
        frame += '\0';

        return frame;
    }

    // ==========================================================
    // 6. SUMMARY
    // ==========================================================
    else if (command == "summary") {
        std::string gameName, user, file;
        ss >> gameName >> user >> file;

        // Check if we have records
        if (eventsHistory.count(gameName) == 0 || eventsHistory[gameName].count(user) == 0) {
            std::cout << "Error: No events found for user " << user << " in game " << gameName << std::endl;
            return "";
        }

        // 1. Create a COPY of the vector (Must NOT be const so we can sort it)
        std::vector<Event> sortedEvents = eventsHistory[gameName][user];

        // 2. Sort the COPY
        std::sort(sortedEvents.begin(), sortedEvents.end(), [](const Event& a, const Event& b) {
            // Helper to check if "before halftime" is true
            bool aBefore = (a.get_game_updates().count("before halftime") && a.get_game_updates().at("before halftime") == "true");
            bool bBefore = (b.get_game_updates().count("before halftime") && b.get_game_updates().at("before halftime") == "true");

            if (aBefore != bBefore) {
                return aBefore; // True (1st half) comes before False (2nd half)
            }
            return a.get_time() < b.get_time(); // Otherwise, sort by time
        });

        // 3. Prepare Stats containers
        std::map<std::string, std::string> gameStats;
        std::map<std::string, std::string> teamAStats;
        std::map<std::string, std::string> teamBStats;
        std::vector<std::string> eventReports;

        // 4. Get Team Names (Safe check)
        std::string teamA = "Team A";
        std::string teamB = "Team B";
        if (!sortedEvents.empty()) {
            teamA = sortedEvents[0].get_team_a_name();
            teamB = sortedEvents[0].get_team_b_name();
        }

        // 5. Process events in CHRONOLOGICAL order (Latest stats overwrite old ones)
        for (const Event& event : sortedEvents) {
             for (auto const& [key, val] : event.get_game_updates()) gameStats[key] = val;
             for (auto const& [key, val] : event.get_team_a_updates()) teamAStats[key] = val;
             for (auto const& [key, val] : event.get_team_b_updates()) teamBStats[key] = val;
             
             // Format: {time} - {name}: {description}
             std::string reportLine = std::to_string(event.get_time()) + " - " + event.get_name() + ":\n" + event.get_discription() + "\n";
             eventReports.push_back(reportLine);
        }

        // 6. Write to file
        std::ofstream summaryFile(file);
        if (!summaryFile.is_open()) {
             std::cout << "Error: Could not open file " << file << std::endl;
             return "";
        }

        summaryFile << teamA << " vs " << teamB << "\n";
        summaryFile << "Game stats:\n";
        for (auto const& [key, val] : gameStats) summaryFile << key << ": " << val << "\n";
        
        summaryFile << teamA << " stats:\n";
        for (auto const& [key, val] : teamAStats) summaryFile << key << ": " << val << "\n";

        summaryFile << teamB << " stats:\n";
        for (auto const& [key, val] : teamBStats) summaryFile << key << ": " << val << "\n";

        summaryFile << "Game event reports:\n";
        for (const std::string& line : eventReports) summaryFile << line << "\n";

        summaryFile.close();
        std::cout << "Summary created in " << file << std::endl;
        return "";
    }
    std::cout << "Unknown command: " << command << std::endl;
    return "";
}

bool StompProtocol::processServerResponse(std::string& serverFrame) {
    std::lock_guard<std::mutex> lk(lock); 

    std::stringstream ss(serverFrame);
    std::string command;
    ss >> command; 

    // 1. Consume the newline after the command
    std::string dummy;
    std::getline(ss, dummy); 

    if (command == SERVER_CONNECTED) {
        isConnected = true;
        std::cout << "Login successful" << std::endl; 
        return false;
    }
    else if (command == SERVER_ERROR) {
        std::cout << "Received Error from Server:" << std::endl;
        std::cout << serverFrame << std::endl;
        isConnected = false;
        shouldTerminateFlag = true;
        return true;
    }
    else if (command == SERVER_RECEIPT) {
        std::string header;
        int receiptId = -1;

        while (std::getline(ss, header)) {
            // 2. Clean up invisible characters (Critical Fix)
            if (header.size() > 0 && header.back() == '\r') {
                header.pop_back();
            }

            // 3. Stop if we hit the empty line
            if (header.empty()) {
                break;
            }

            if (header.find("receipt-id:") == 0) {
                std::string idStr = header.substr(11); // Length of "receipt-id:"
                try {
                    receiptId = std::stoi(idStr);
                } catch (...) {
                    std::cout << "Error: Failed to parse receipt ID from: " << idStr << std::endl;
                }
            }
        }

        if (receiptId != -1 && receiptIdToAction.count(receiptId)) {
            std::string action = receiptIdToAction[receiptId];
            
            // This is the Client Confirmation Print
            

            if (action == "logout") {
                shouldTerminateFlag = true;
                isConnected = false;
                std::cout << "Logout successful" << std::endl;
                return true; 
            }
            else
                std::cout << action << std::endl;
            receiptIdToAction.erase(receiptId);
        }
        
        return false;
    }
    else if (command == SERVER_MESSAGE) {
        std::string header;
        std::string gameName;
        std::string body;
        
        // Parse Headers
        while (std::getline(ss, header)) {
             if (header.size() > 0 && header.back() == '\r') header.pop_back();
             if (header.empty()) break;

             if (header.find("destination:") == 0) {
                 gameName = header.substr(12);
             }
        }

        // Parse Body
        std::string line;
        while (std::getline(ss, line)) {
            if (line.size() > 0 && line.back() == '\r') line.pop_back();
            if (line.length() > 0 && line.back() == '\0') {
                 line.pop_back(); 
                 body += line;
                 break;
            }
            body += line + "\n";
        }

        std::cout << "Received Message from " << gameName << ":" << std::endl;
        std::cout << body << std::endl;

        return false;
    }
    return false;
}
bool StompProtocol::shouldTerminate() {
    std::lock_guard<std::mutex> locker(lock);
    return shouldTerminateFlag;
}

void StompProtocol::setConnected(bool status) {
    isConnected = status;
}