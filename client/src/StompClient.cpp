#include <stdlib.h>
#include <iostream>
#include <thread>
#include <vector>
#include <string>

#include "../include/ConnectionHandler.h"
#include "../include/StompProtocol.h"

void socketListener(ConnectionHandler* handler, StompProtocol* protocol) {
    while (!protocol->shouldTerminate()) {
        std::string answer;
       
        if (!handler->getFrameAscii(answer, '\0')) { 
            std::cout << "Disconnected. Exiting...\n" << std::endl;
            break;
        }
       
        bool shouldStop = protocol->processServerResponse(answer);
        if (shouldStop) {
             break;
        }
    }
}

int main(int argc, char *argv[]) {
    while (true) {
        std::cout << "Please log in (login {host:port} {username} {password}):" << std::endl;
        const short bufsize = 1024;
        char buf[bufsize];
        std::cin.getline(buf, bufsize);
        std::string line(buf);

        std::stringstream ss(line);
        std::string command;
        ss >> command;

        if (command == "login") {
            std::string hostPort, username, password;
            ss >> hostPort >> username >> password;
            size_t colonPos = hostPort.find(':');
            if (colonPos == std::string::npos) {
                std::cout << "Invalid host:port format" << std::endl;
                continue;
            }

            std::string host = hostPort.substr(0, colonPos);
            short port = (short)stoi(hostPort.substr(colonPos + 1));

            ConnectionHandler connectionHandler(host, port);
            if (!connectionHandler.connect()) {
                std::cerr << "Cannot connect to " << host << ":" << port << std::endl;
                continue;
            }

            StompProtocol protocol;
            
            std::string loginFrame = protocol.processKeyboardCommand(line);
            
            if (!connectionHandler.sendBytes(loginFrame.c_str(), loginFrame.length())) {
                std::cout << "Failed to send login frame" << std::endl;
                continue;
            }

            std::thread listenerThread(socketListener, &connectionHandler, &protocol);

            while (!protocol.shouldTerminate()) {
                char cmdBuf[bufsize];
                std::cin.getline(cmdBuf, bufsize);
                std::string cmdLine(cmdBuf);

                std::string frame = protocol.processKeyboardCommand(cmdLine);

                if (!frame.empty()) {
                    if (!connectionHandler.sendBytes(frame.c_str(), frame.length())) {
                        std::cout << "Error sending message" << std::endl;
                        break;
                    }
                }
            }

            listenerThread.join(); 
            return 0;
        } 
        else {
            std::cout << "You must log in first." << std::endl;
        }
    }
    return 0;
}