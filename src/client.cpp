#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <vector>
#include <cstring>
#include "ticker.h"
#include <iomanip>
#include <chrono>


int main() {
    QuoteTick tick;

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(5000);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    bind(sock, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr));

    std::cout << "listening on port 5k... \n";

    const int timestampWidth = 22;
    const int seqNumWidth = 8;
    const int symbolIdWidth = 10;
    const int priceWidth = 12;
    const int sizeWidth = 10;
    const int qConditionWidth = 10;
    const int latencyWidth = 14;
    const int plWidth = 14;

    int32_t packets_lost = 0;
    int32_t current_seq = tick.seq_number;
    int32_t last_seq = current_seq - 1;

    std::cout << std::left
        << std::setw(timestampWidth) << "timestamp"
        << std::setw(seqNumWidth) << "seq"
        << std::setw(symbolIdWidth) << "symbol"
        << std::setw(priceWidth) << "bid"
        << std::setw(priceWidth) << "ask"
        << std::setw(sizeWidth) << "bidsz"
        << std::setw(sizeWidth) << "asksz"
        << std::setw(qConditionWidth) << "cond"
        << std::setw(latencyWidth) << "latency(ms)"
        << std::setw(timestampWidth) << "packet loss"
        << std::endl;

    while (true) {
        char buffer[36];
        sockaddr_in fromAddr{};
        socklen_t fromLen = sizeof(fromAddr);

        int bytesReceived = recvfrom(sock, buffer, sizeof(buffer), 0,
            reinterpret_cast<sockaddr*>(&fromAddr), &fromLen);

        // capture receive time as early as possible, right after the packet lands
        auto receivedAt = std::chrono::system_clock::now();

        if (bytesReceived != 36) {
            std::cerr << "bytes not received \n";
            continue;
        }

        if (current_seq != last_seq + 1) {
            ++packets_lost;
        }

        size_t offset = 0;
        std::memcpy(&tick.timestamp_ns, buffer + offset, sizeof(tick.timestamp_ns));
        offset += sizeof(tick.timestamp_ns);
        std::memcpy(&tick.symbol_id, buffer + offset, sizeof(tick.symbol_id));
        offset += sizeof(tick.symbol_id);
        std::memcpy(&tick.seq_number, buffer + offset, sizeof(tick.seq_number));
        offset += sizeof(tick.seq_number);
        std::memcpy(&tick.bid_price, buffer + offset, sizeof(tick.bid_price));
        offset += sizeof(tick.bid_price);
        std::memcpy(&tick.ask_price, buffer + offset, sizeof(tick.ask_price));
        offset += sizeof(tick.ask_price);
        std::memcpy(&tick.bid_size, buffer + offset, sizeof(tick.bid_size));
        offset += sizeof(tick.bid_size);
        std::memcpy(&tick.ask_size, buffer + offset, sizeof(tick.ask_size));
        offset += sizeof(tick.ask_size);
        std::memcpy(&tick.quote_condition, buffer + offset, sizeof(tick.quote_condition));
        offset += sizeof(tick.quote_condition);


        int64_t receivedNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
            receivedAt.time_since_epoch()).count();
        int64_t latencyNs = receivedNs - tick.timestamp_ns;
        double latencyMs = latencyNs / 1'000'000.0;

        std::cout << std::left
            << std::setw(timestampWidth) << tick.timestamp_ns
            << std::setw(seqNumWidth) << tick.seq_number
            << std::setw(symbolIdWidth) << tick.symbol_id
            << std::setw(priceWidth) << tick.bid_price
            << std::setw(priceWidth) << tick.ask_price
            << std::setw(sizeWidth) << tick.bid_size
            << std::setw(sizeWidth) << tick.ask_size
            << std::setw(qConditionWidth) << tick.quote_condition
            << std::setw(latencyWidth) << latencyMs
            << std::setw(plWidth) << packets_lost
            << std::endl;
    }

    close(sock);
    return 0;
}
