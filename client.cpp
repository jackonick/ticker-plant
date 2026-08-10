#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <vector>
#include <cstring>
#include "ticker.h"


int main() {
	QuoteTick tick;

	sockaddr_in serverAddr{};
	serverAddr.sin_family = AF_INET;
	serverAddr.sin_port = htons(5000);
	serverAddr.sin_addr.s_addr = INADDR_ANY;

	int sock = socket(AF_INET, SOCK_DGRAM, 0);

	bind(sock, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr));

	std::cout << "listening on port 5k... \n";

	while (true) {
		char buffer[36];
		sockaddr_in fromAddr{};
		socklen_t fromLen = sizeof(fromAddr);

		int bytesReceived = recvfrom(sock, buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr*>
			(&fromAddr), &fromLen);


		char senderIp[INET_ADDRSTRLEN];
		inet_ntop(AF_INET, &fromAddr.sin_addr, senderIp, sizeof(senderIp));
		std::cout << "recieved packets from: " << senderIp << ":" << ntohs(fromAddr.sin_port) << " \n";
		std::cout << "contents: \n";

		if (bytesReceived != 36) {
			std::cerr << "bytes not received \n";
			continue;
		}

		size_t offset = 0;
		std::memcpy(&tick.timestamp_ns, buffer + offset, sizeof(tick.timestamp_ns));
		offset += sizeof(tick.timestamp_ns);
		std::cout << "timestamp: " << tick.timestamp_ns << " \n";

		std::memcpy(&tick.symbol_id, buffer + offset, sizeof(tick.symbol_id));
		offset += sizeof(tick.symbol_id);
		std::cout << "symbol id: " << tick.symbol_id << " \n";

		std::memcpy(&tick.seq_number, buffer + offset, sizeof(tick.seq_number));
		offset += sizeof(tick.seq_number);
		std::cout << "sequence number: " << tick.seq_number << " \n";

		std::memcpy(&tick.bid_price, buffer + offset, sizeof(tick.bid_price));
		offset += sizeof(tick.bid_price);
		std::cout << "bid price: " << tick.bid_price << " \n";

		std::memcpy(&tick.ask_price, buffer + offset, sizeof(tick.ask_price));
		offset += sizeof(tick.ask_price);
		std::cout << "ask price: " << tick.ask_price << " \n";

		std::memcpy(&tick.bid_size, buffer + offset, sizeof(tick.bid_size));
		offset += sizeof(tick.bid_size);
		std::cout << "bid size: " << tick.bid_size << " \n";

		std::memcpy(&tick.ask_size, buffer + offset, sizeof(tick.ask_size));
		offset += sizeof(tick.ask_size);
		std::cout << "ask_size: " << tick.ask_size << " \n";

		std::memcpy(&tick.quote_condition, buffer + offset, sizeof(tick.quote_condition));
		offset += sizeof(tick.quote_condition);
		std::cout << "quote condition: " << tick.quote_condition << " \n";
	}

	close(sock);
	return 0;
}