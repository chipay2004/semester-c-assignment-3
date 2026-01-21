#include <stdlib.h>
#include <iostream>
#include <thread>
#include <vector>
#include <string>

#include "../include/ConnectionHandler.h"
#include "../include/StompProtocol.h"

// This function will run in a separate thread.
// It listens to the server and passes everything to the protocol.
void socketListener(ConnectionHandler* handler, StompProtocol* protocol) {
    while (!protocol->shouldTerminate()) {
        std::string answer;
        
        // Blocking call: waits for data from server
        // We use getLine because STOMP frames end with \0, 
        // but ConnectionHandler usually reads until \n. 
        // Ideally, we read byte-by-byte or use a delimiter.
        // For this assignment's standard handler, getLine is often used 
        // loop logic depends on specific ConnectionHandler implementation.
        // We will assume getLine works for the basic text protocol.
        
        if (!handler->getFrameAscii(answer, '\0')) { 
            std::cout << "Disconnected. Exiting...\n" << std::endl;
            break;
        }
        
        // Remove the delimiter if the handler adds one (like \n)
        // But STOMP frames might be multi-line.
        // NOTE: Standard Stomp frames end with '\0'.
        // The protocol parser handles the raw string.
        
        // Pass the raw data to our protocol to parse
        bool shouldStop = protocol->processServerResponse(answer);
        if (shouldStop) {
             break;
        }
    }
}

int main(int argc, char *argv[]) {
    // We do not connect immediately. We wait for the user to type "login ..."
    
    while (true) {
        std::cout << "Please log in (login {host:port} {username} {password}):" << std::endl;
        const short bufsize = 1024;
        char buf[bufsize];
        std::cin.getline(buf, bufsize);
        std::string line(buf);

        // 1. Check if the command is "login"
        std::stringstream ss(line);
        std::string command;
        ss >> command;

        if (command == "login") {
            std::string hostPort, username, password;
            ss >> hostPort >> username >> password;

            // 2. Parse host and port
            size_t colonPos = hostPort.find(':');
            if (colonPos == std::string::npos) {
                std::cout << "Invalid host:port format" << std::endl;
                continue;
            }

            std::string host = hostPort.substr(0, colonPos);
            short port = (short)stoi(hostPort.substr(colonPos + 1));

            // 3. Connect to Server
            ConnectionHandler connectionHandler(host, port);
            if (!connectionHandler.connect()) {
                std::cerr << "Cannot connect to " << host << ":" << port << std::endl;
                continue;
            }

            // 4. Create Protocol and Process Login
            StompProtocol protocol;
            
            // Generate the CONNECT frame
            std::string loginFrame = protocol.processKeyboardCommand(line);
            
            // Send it (using sendBytes to ensure \0 is sent)
            if (!connectionHandler.sendBytes(loginFrame.c_str(), loginFrame.length())) {
                std::cout << "Failed to send login frame" << std::endl;
                continue;
            }

            // 5. Start the background thread (Listening to Socket)
            // We pass pointers to the handler and protocol so the thread can use them.
            std::thread listenerThread(socketListener, &connectionHandler, &protocol);

            // 6. Main Loop (Listening to Keyboard)
            while (!protocol.shouldTerminate()) {
                char cmdBuf[bufsize];
                std::cin.getline(cmdBuf, bufsize);
                std::string cmdLine(cmdBuf);

                // Protocol processes input -> returns Frame String
                std::string frame = protocol.processKeyboardCommand(cmdLine);

                // If frame is not empty, send it
                if (!frame.empty()) {
                    if (!connectionHandler.sendBytes(frame.c_str(), frame.length())) {
                        std::cout << "Error sending message" << std::endl;
                        break; // Connection likely broken
                    }
                }
            }

            // 7. Cleanup
            // If we got here, shouldTerminate is true (logout happened)
            listenerThread.join(); // Wait for thread to die
            return 0; // Exit program
        } 
        else {
            std::cout << "You must log in first." << std::endl;
        }
    }
    return 0;
}