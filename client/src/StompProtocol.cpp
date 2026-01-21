#include <iostream>
#include <sstream>
#include <fstream>
#include <string>
#include <map>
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

        // Check if we even have records for this game/user
        if (eventsHistory.count(gameName) == 0 || eventsHistory[gameName].count(user) == 0) {
            std::cout << "Error: No events found for user " << user << " in game " << gameName << std::endl;
            return "";
        }

        // 2. Aggregate Stats (The "Latest Value Wins" Logic)
        std::map<std::string, std::string> gameStats;
        std::map<std::string, std::string> teamAStats;
        std::map<std::string, std::string> teamBStats;
        std::vector<std::string> eventReports;

        // Get the list of events from our history
        const std::vector<Event>& events = eventsHistory[gameName][user];
        
        // Grab team names from the first event (they don't change)
        std::string teamA = events[0].get_team_a_name();
        std::string teamB = events[0].get_team_b_name();

        for (const Event& event : events) {
             // A. Update Game Stats (Overwrite with new values)
             for (auto const& [key, val] : event.get_game_updates()) {
                 gameStats[key] = val;
             }
             
             // B. Update Team A Stats
             for (auto const& [key, val] : event.get_team_a_updates()) {
                 teamAStats[key] = val;
             }

             // C. Update Team B Stats
             for (auto const& [key, val] : event.get_team_b_updates()) {
                 teamBStats[key] = val;
             }

             // D. Collect Description strings
             // Format: {time} - {name}: {description}
             std::string reportLine = std::to_string(event.get_time()) + " - " + event.get_name() + ":\n" + event.get_discription() + "\n";
             eventReports.push_back(reportLine);
        }

        // 3. Write the formatted report to the file
        std::ofstream summaryFile(file);
        if (!summaryFile.is_open()) {
             std::cout << "Error: Could not open file " << file << std::endl;
             return "";
        }

        // Header
        summaryFile << teamA << " vs " << teamB << "\n";
        
        // Section 1: General Stats
        summaryFile << "Game stats:\n";
        for (auto const& [key, val] : gameStats) {
            summaryFile << key << ": " << val << "\n";
        }
        
        // Section 2: Team A Stats
        summaryFile << teamA << " stats:\n";
        for (auto const& [key, val] : teamAStats) {
            summaryFile << key << ": " << val << "\n";
        }

        // Section 3: Team B Stats
        summaryFile << teamB << " stats:\n";
        for (auto const& [key, val] : teamBStats) {
             summaryFile << key << ": " << val << "\n";
        }

        // Section 4: Event Reports
        summaryFile << "Game event reports:\n";
        for (const std::string& line : eventReports) {
            summaryFile << line << "\n";
        }

        summaryFile.close();
        std::cout << "Summary created in " << file << std::endl;
        return "";
    }
    std::cout << "Unknown command: " << command << std::endl;
    return "";
}

bool StompProtocol::processServerResponse(std::string& serverFrame) {

    std::lock_guard<std::mutex> locker(lock);

    std::stringstream ss(serverFrame); 
    std::string command;
    ss >> command;
    
    if (command == SERVER_CONNECTED) {
        isConnected = true;
        std::cout << "Login successful" << std::endl; // 
        return false;
    }

    // ==========================================================
    // 2. ERROR
    // ==========================================================
    else if (command == SERVER_ERROR) {
        // We should try to extract the "message" header to print the specific error
        // But for now, printing the whole frame or a generic message is a good start.
        std::cout << "Received Error from Server:" << std::endl;
        std::cout << serverFrame << std::endl; 
        
        // The instructions say: "The server... MUST then close the connection just after sending the ERROR frame." 
        isConnected = false;
        shouldTerminateFlag = true;
        return true;
    }

    // ==========================================================
    // 3.RECEIPT
    // ==========================================================

    else if (command == SERVER_RECEIPT) {
        std::string header;
        int receiptId = -1;

        //find the receite id from the frame
        while (std::getline(ss, header) && header != "") {
            if (header.find("receipt-id:") == 0) {
                std::string idStr = header.substr(11);
                receiptId = std::stoi(idStr);
            }
        }

        if (receiptId != -1 && receiptIdToAction.count(receiptId)) {
            std::string action = receiptIdToAction[receiptId];
            
            std::cout << action << std::endl;

            if (action == "logout") {
                shouldTerminateFlag = true;
                isConnected = false;
                
                return true; 
            }
            receiptIdToAction.erase(receiptId);
        }
        
        return false;
    }

    // ==========================================================
    // 4. MESSAGE FRAME
    // Server sends us a game update (event)
    // ==========================================================
    else if (command == SERVER_MESSAGE) {
        std::string header;
        std::string gameName;
        std::string body;
        
        while (std::getline(ss, header) && header != "") {
             if (header.find("destination:") == 0) {
                 // Format is "destination:/topic/game_name" or "destination:/game_name"
                 // The assignment examples usually show "/topic/" or just "/"
                 // We just want to print what's there or clean it up.
                 // Let's just grab the whole value for now.
                 gameName = header.substr(12); // Length of "destination:"
             }
        }

        // 2. Read the Body
        // The rest of the stream 'ss' is the body (the event details)
        // We read it until the null character
        std::string line;
        while (std::getline(ss, line)) {
            // Stop if we hit the null character (end of frame)
            if (line.length() > 0 && line.back() == '\0') {
                 line.pop_back(); // Remove the null char
                 body += line;
                 break;
            }
            body += line + "\n";
        }

        // 3. Print the Update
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