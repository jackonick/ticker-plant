#include <iostream>
#include <fstream>
#include <cstdint>
#include <random>
#include <unordered_map>
#include <string>
#include <cmath>
#include <chrono>
#include "ticker.h"
#include <ws2tcpip.h>
#include <cstring>
#include <thread>
#include <queue>
#include <mutex>

#pragma comment(lib, "ws2_32.lib")

QuoteTick createTicks(std::pair<const int32_t, int32_t>& pair, const std::mt19937& gen, int32_t& seq_number, int64_t& ns) { //last_prices is passed by reference
    QuoteTick tick{};

    int32_t drift{ 0 };
    double volatility{ 0.20 };
    double dt{ 1.0 / (252.0 * 6.5 * 3600.0) };
    std::normal_distribution<double> zDist(0.0, 1.0);
    double z = zDist(gen);

    double old_price = pair.second;

    double new_price = old_price * exp((drift - 0.5 * (volatility * volatility)) 
        * dt + volatility * sqrt(dt) * z);

    pair.second = new_price; 
    tick.symbol_id = pair.first;

    double spread{ new_price * 0.005 }; 

    double bid_price = static_cast<int32_t>(new_price - spread / 2);
    double ask_price = static_cast<int32_t>(new_price + spread / 2);

    std::uniform_int_distribution<int32_t> randomSize(1, 10000);
    int32_t bid_size = randomSize(gen); 
    int32_t ask_size = randomSize(gen);

    ++seq_number;

    std::uniform_int_distribution<int32_t> randomNs(1000, 1000000);
    ns += randomNs(gen);

    tick.bid_price = bid_price;
    tick.ask_price = ask_price;
    tick.bid_size = bid_size;
    tick.ask_size = ask_size;
    tick.seq_number = seq_number;
    tick.timestamp_ns = ns;
    tick.quote_condition = 0;

    return tick;
}

std::vector<int32_t> loadIds() {
    std::ifstream file("tickerIds.jack");

    if (!file.is_open()) {
        std::cerr << "file could not be opened.\n";
        return {};
    }

    std::vector<int32_t> tickers;
    std::string line;

    while (std::getline(file, line)) {

        size_t commaPos = line.find(',');
        std::string numPart = line.substr(0, commaPos);
        int value = std::stoi(numPart);
        tickers.push_back(value);
    }

    return tickers;
}

// Receiver thread function - listens for incoming messages on port 5000
void receiverThread(SOCKET sock, std::queue<QuoteTick>& missedTicks, std::mutex& tickMutex, sockaddr_in& clientAddr) {

    char recvBuffer[sizeof(int32_t)];
    sockaddr_in senderAddr{};
    int senderAddrLen = sizeof(senderAddr);

    while (true) {
        int recvLen = recvfrom(sock, recvBuffer, sizeof(recvBuffer), 0,
            reinterpret_cast<sockaddr*>(&senderAddr), &senderAddrLen);

        if (recvLen > 0) {
            // Deserialize received value
            int32_t receivedValue = *reinterpret_cast<int32_t*>(recvBuffer);

            if (receivedValue == 42) {
                std::cout << ">>> Received missing packet identifier from client. Sending missed packet...\n";

                // Lock the mutex to safely access missed ticks
                {
                    std::lock_guard<std::mutex> lock(tickMutex);

                    if (!missedTicks.empty()) {
                        QuoteTick missedTick = missedTicks.front();
                        missedTicks.pop();

                        // Serialize the missed tick and send it back
                        char resendBuffer[36];
                        size_t offset = 0;

                        std::memcpy(resendBuffer + offset, &missedTick.timestamp_ns, sizeof(missedTick.timestamp_ns));
                        offset += sizeof(missedTick.timestamp_ns);

                        std::memcpy(resendBuffer + offset, &missedTick.symbol_id, sizeof(missedTick.symbol_id));
                        offset += sizeof(missedTick.symbol_id);

                        std::memcpy(resendBuffer + offset, &missedTick.seq_number, sizeof(missedTick.seq_number));
                        offset += sizeof(missedTick.seq_number);

                        std::memcpy(resendBuffer + offset, &missedTick.bid_price, sizeof(missedTick.bid_price));
                        offset += sizeof(missedTick.bid_price);

                        std::memcpy(resendBuffer + offset, &missedTick.ask_price, sizeof(missedTick.ask_price));
                        offset += sizeof(missedTick.ask_price);

                        std::memcpy(resendBuffer + offset, &missedTick.bid_size, sizeof(missedTick.bid_size));
                        offset += sizeof(missedTick.bid_size);

                        std::memcpy(resendBuffer + offset, &missedTick.ask_size, sizeof(missedTick.ask_size));
                        offset += sizeof(missedTick.ask_size);

                        std::memcpy(resendBuffer + offset, &missedTick.quote_condition, sizeof(missedTick.quote_condition));
                        offset += sizeof(missedTick.quote_condition);

                        sendto(sock, resendBuffer, sizeof(resendBuffer), 0,
                            reinterpret_cast<sockaddr*>(&clientAddr), sizeof(clientAddr));

                        std::cout << ">>> Resent missed tick for symbol " << missedTick.symbol_id << "\n";
                    }
                    else {
                        std::cout << ">>> No missed ticks to resend.\n";
                    }
                }
            }
        }
    }
}

int main() {
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    // Bind socket to port 5000 to receive data
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(5000);
    serverAddr.sin_addr.s_addr = INADDR_ANY;  // Listen on all interfaces

    if (bind(sock, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed: " << WSAGetLastError() << "\n";
        closesocket(sock);
        WSACleanup();
        return -1;
    }

    sockaddr_in clientAddr{};
    clientAddr.sin_family = AF_INET;
    clientAddr.sin_port = htons(5000);
    inet_pton(AF_INET, "10.0.0.92", &clientAddr.sin_addr);

    std::cout << "Server bound on port 5000. Listening and sending...\n";

    // Queue to store missed ticks and mutex for thread safety
    std::queue<QuoteTick> missedTicks;
    std::mutex tickMutex;

    // Start receiver thread
    std::thread receiver(receiverThread, sock, std::ref(missedTicks), std::ref(tickMutex), std::ref(clientAddr));
    receiver.detach();  // Detach so thread runs independently

    std::vector<int32_t> ids = loadIds();
    if (ids.empty()) {
        std::cerr << "failed to load id's\n";
        return -1;
    }

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<int32_t> priceDist(50.0, 500.0);
    std::unordered_map<int32_t, int32_t> last_prices; //ex: xxx, 50025

    for (const auto& id : ids) {
        double p = priceDist(gen);
        p = static_cast<int32_t>(p * 100);
        last_prices[id] = p;
    }

    for (const auto& pair : last_prices) {
        std::cout << pair.first << " ," << pair.second << "\n";
    }

    int32_t seq_number{ 1 };
    auto now = std::chrono::system_clock::now();
    int64_t ns = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();

    while (true) {
        for (auto& pair : last_prices) {
            QuoteTick tick = createTicks(pair, gen, seq_number, ns);

            char buffer[36];
            size_t offset = 0;

            std::memcpy(buffer + offset, &tick.timestamp_ns, sizeof(tick.timestamp_ns));
            offset += sizeof(tick.timestamp_ns);

            std::memcpy(buffer + offset, &tick.symbol_id, sizeof(tick.symbol_id));
            offset += sizeof(tick.symbol_id);

            std::memcpy(buffer + offset, &tick.seq_number, sizeof(tick.seq_number));
            offset += sizeof(tick.seq_number);

            std::memcpy(buffer + offset, &tick.bid_price, sizeof(tick.bid_price));
            offset += sizeof(tick.bid_price);

            std::memcpy(buffer + offset, &tick.ask_price, sizeof(tick.ask_price));
            offset += sizeof(tick.ask_price);

            std::memcpy(buffer + offset, &tick.bid_size, sizeof(tick.bid_size));
            offset += sizeof(tick.bid_size);

            std::memcpy(buffer + offset, &tick.ask_size, sizeof(tick.ask_size));
            offset += sizeof(tick.ask_size);

            std::memcpy(buffer + offset, &tick.quote_condition, sizeof(tick.quote_condition));
            offset += sizeof(tick.quote_condition);

            for (size_t i = 0; i < sizeof(buffer); ++i) {
                printf("%02X ", static_cast<unsigned char>(buffer[i]));
            }
            printf("\n");

            sendto(sock, buffer, sizeof(buffer), 0,
                reinterpret_cast<sockaddr*>(&clientAddr), sizeof(clientAddr));

            std::cout << "sent tick for symbol " << tick.symbol_id << "\n";

            // Add tick to missed queue (lock for thread safety)
            {
                std::lock_guard<std::mutex> lock(tickMutex);
                missedTicks.push(tick);
            }
        }
    }
    return 0;
}
