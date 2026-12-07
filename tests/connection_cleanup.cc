#include "net/Inet4Address.h"
#include "net/Socket.h"
#include "net/TcpClient.h"
#include "reactor/EventLoop.h"

#include <filesystem>
#include <iostream>
#include <iterator>

namespace
{
    auto openDescriptors()
    {
        using Directory = std::filesystem::directory_iterator;
        return std::distance(Directory("/proc/self/fd"), Directory());
    }
}

int main()
{
    // A bound but non-listening loopback port behaves like an offline game server.
    ev::net::Socket offlineServer(static_cast<sa_family_t>(AF_INET));
    offlineServer.bind(ev::net::Inet4Address(0, true));
    const auto endpoint = offlineServer.localAddress();
    const auto baseline = openDescriptors();
    for(int attempt = 0; attempt < 3; ++attempt)
    {
        ev::reactor::EventLoop loop;
        ev::net::TcpClient client(&loop, endpoint);
        client.connect();
        loop.runAfter(0.05, [&loop] { loop.quit(); });
        loop.loop();
    }
    const auto remaining = openDescriptors() - baseline;
    if(remaining != 0)
        std::cerr << remaining << " descriptors left after three cancelled connections\n";
    return remaining != 0;
}
