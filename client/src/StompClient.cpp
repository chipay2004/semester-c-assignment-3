#include <stdlib.h>
#include "../include/ConnectionHandler.h"
#include "../include/StompProtocol.h"
#include <thread>


void keyboardHandler(ConnectionHandler& handler, StompProtocol& protocol, std::atomic<bool>& shouldTerminate);
void socketHandler(ConnectionHandler& handler, StompProtocol& protocol, std::atomic<bool>& shouldTerminate);

int main(int argc, char *argv[]) 
{
	if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " host port" << std::endl << std::endl;
        return -1;
    }
    std::string host = argv[1];
    short port = atoi(argv[2]);
	ConnectionHandler connectionHandler(host, port);
    if (!connectionHandler.connect()) {
        std::cerr << "Cannot connect to " << host << ":" << port << std::endl;
        return 1;
    }
	StompProtocol stompProtocol;
	std::atomic<bool> shouldTerminate(false);
	std::thread keyboardInput(keyboardHandler, std::ref(connectionHandler), std::ref(stompProtocol), std::ref(shouldTerminate));
	std::thread socketInput(socketHandler, std::ref(connectionHandler), std::ref(stompProtocol), std::ref(shouldTerminate));
    
	keyboardInput.join();
	socketInput.join();


	
	return 0;
}


void keyboardHandler(ConnectionHandler& handler, StompProtocol& protocol, std::atomic<bool>& shouldTerminate)
{	
	
	while(!shouldTerminate)
	{
		const short bufsize = 1024;
        char buf[bufsize];
        std::cin.getline(buf, bufsize);
		std::string line(buf);
		int len = line.length();
		if (shouldTerminate) break;
		std::string msgToSend = protocol.createMsg(line);
		if (!handler.sendLine(msgToSend)) 
		{
            std::cout << "Disconnected. Exiting...\n" << std::endl;
            shouldTerminate = true;
			break;
        }

	}

}


void socketHandler(ConnectionHandler& handler, StompProtocol& protocol, std::atomic<bool>& shouldTerminate)
{
	while(!shouldTerminate)
	{
		std::string answer;
		if (!handler.getLine(answer)) 
		{
            std::cout << "Disconnected. Exiting...\n" << std::endl;
            break;
        }	
		if(protocol.handleMsg(answer))
			shouldTerminate.exchange(true);
	}

	handler.close();


}