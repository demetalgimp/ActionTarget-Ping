#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdint.h>
#include <sys/socket.h>
#include <alloca.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip_icmp.h>
#include <sys/wait.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <iostream>
#include <vector>

#include "shared.hpp"
#include "String.hpp"

using namespace Tools;

// #define MAX_PEGBOARD 100
// #include <queue>

#define ADDRLEN_FROM_FAMILY(af_family) (af_family == AF_INET? sizeof(struct sockaddr_in): sizeof(struct sockaddr_in6))
enum VerboseLevel {
	eNoVerbosity, eMinimalVerbosity, eMaximalVerbosity
};
VerboseLevel mVerboseLevel;
#define VERBOSE(tier, cmd) if (mVerboseLevel >= tier) {cmd};

const char *mSocketTypeNames[SOCK_PACKET+1] = {
	"(null)", "Stream", "Datagram", "Raw", "Sequenced, reliable, connection-based, datagrams",
	"Sequenced, reliable, connection-based, datagrams", "Datagram Congestion Control", "(null)",
	"(null)", "(null)", "Packet"
};
const char *mSocketFamilyNames[PF_MAX] = {
	"Unspecified (0)", "Unix pipe (1)", "IPv4 (2)", "AX25 (3)", "IPX (4)", "Appletalk (5)", "NetRom (6)",
	"Bridge (7)", "ATMPVC (8)", "X25 (9)", "IPv6", "ROSE (11)", "DECnet (12)", "NETBEUI (13)", "Security (14)",
	"Key (15)", "Netlink (16)", "Packet (17)", "ASH (18)", "ECONET (19)", "ATMSVC (20)", "RDS (21)", "SNA (22)",
	"IRDA (23)", "PPPOX (24)", "WanPipe (25)", "LLC (26)", "IB (27)", "MPLS (28)", "CAN (29)", "TIPC (30)",
	"Bluetooth (31)", "IUCV (32)", "RXRPC (33)", "ISDN (34)", "PHONET (35)", "IEEE802154 (36)", "CAIF (37)",
	"ALG (38)", "NFC (39)", "VSOCK (40)", "KCM (41)", "QIPCRTR (42)", "SMC (43)", "XDP (44)", "MCTP (45)"
};

#define MAX_MSG         1024

struct ClientPort {
    sa_family_t af_family;
    uint16_t port;
    String address;
    ClientPort(int af_family, uint16_t port, const String& address)
            : af_family(af_family), port(port), address(address) {}
    friend std::ostream& operator<<(std::ostream& stream, const ClientPort& client_port) {
        // char tmps[30];
        // inet_ntop(client_port.af_family, &client_port., tmps, sizeof(tmps));
        return (stream << "\tFamily=" << mSocketFamilyNames[client_port.af_family] << " "
                        << "client-string-address='" << client_port.address << "' "
                        << "client-port=" << std::hex << client_port.port << "\n");
    }
};

pthread_attr_t p_attr;

void *receiver(void *arg) {
    ClientPort *port = reinterpret_cast<ClientPort*>(arg);
    uint16_t my_portnum = port->port;

    int sd;
    if ( (sd = socket(port->af_family, SOCK_DGRAM, 0)) > 0 ) {

        socklen_t SHARED = 1;
        if ( setsockopt(sd, SOL_SOCKET, SO_REUSEPORT, &SHARED, sizeof(SHARED)) == 0 ) {   // <-- Ensure that the port is "unlocked."

            struct sockaddr_in addr_in = {
                        .sin_family = port->af_family,
                        .sin_port = htons(my_portnum),
                        .sin_addr = {.s_addr = 0},
                        .sin_zero = {0}
                    };
            struct sockaddr *addr = reinterpret_cast<struct sockaddr*>(&addr_in);
            if ( bind(sd, addr, sizeof(addr_in)) == 0 ) {

                while (true) {
                    char buffer[MAX_MSG];
                    socklen_t addrlen = sizeof(addr_in);
                    fprintf(stderr, "myport=%04X... ", addr_in.sin_port);
                    int bytes = recvfrom(sd, buffer, sizeof(buffer), 0, addr, &addrlen);
                    fprintf(stderr, "got it!...");
                    sendto(sd, buffer, bytes, 0, addr, addrlen);
                }

            } else { fprintf(stderr, "%s[%d]: %s error: %s\n", __FUNCTION__, __LINE__, "bind()", strerror(errno)); }
        } else { fprintf(stderr, "%s[%d]: %s error: %s\n", __FUNCTION__, __LINE__, "setsockopt()", strerror(errno)); }
    } else { fprintf(stderr, "%s[%d]: %s error: %s\n", __FUNCTION__, __LINE__, "socket()", strerror(errno)); }
    return arg;
}

// struct ThreadBackpack {
//     SocketAddr_Union mSocketAddress;
//     ThreadBackpack(int af_family, uint16_t portnum, const String& address) {
//         inet_pton(af_family, address.GetText(), &mSocketAddress.u_addr_in.sin_addr);
//     }
// };

void *sender(void *arg) {
    ClientPort *port = reinterpret_cast<ClientPort*>(arg);
    static int sd;
    pthread_t tid;
    pthread_create(&tid, &p_attr, [](void*) -> void* {
        char buffer[MAX_MSG];
        struct sockaddr_in addr_in;
        struct sockaddr *addr = reinterpret_cast<struct sockaddr*>(&addr_in);
        socklen_t addrlen = sizeof(addr);
        while (true) {
            int bytes = recvfrom(sd, buffer, sizeof(buffer), 0, addr, &addrlen);
            fprintf(stderr, "got echo (bytes=%d)!\n", bytes);
        }
        return nullptr;
    }, nullptr);

    if ( (sd = socket(port->af_family, SOCK_DGRAM, 0)) > 0 ) {

        struct sockaddr_in addr_in;
        addr_in.sin_family = port->af_family;
        addr_in.sin_port = htons(port->port);
        inet_pton(port->af_family, port->address.GetText(), &addr_in.sin_addr);

fprintf(stderr, "\n1!!!!!!!!!!!!!!! backpack->af_family=%d backpack->client_port=%04X  backpack->sin_addr=%08X\n", addr_in.sin_family, addr_in.sin_port, addr_in.sin_addr.s_addr);
        struct sockaddr *addr = reinterpret_cast<struct sockaddr*>(&addr_in);

        while (true) {
            socklen_t addrlen = sizeof(addr_in);
            // fprintf(stderr, "target %08X:%04X... ", addr_in.sin_addr.s_addr, addr_in.sin_port);
            char buffer[MAX_MSG];
            sendto(sd, buffer, sizeof(buffer), 0, addr, addrlen);
            fprintf(stderr, "sent it!.... ");
            sleep(1);
        }

    } else { fprintf(stderr, "%s[%d]: %s error: %s\n", __FUNCTION__, __LINE__, "socket()", strerror(errno)); }
    return arg;
}
// 	class AddressInfo {
// 		int flags;
// 		int family;
// 		int socktype;
// 		int protocol;
// 		socklen_t address_len;
// 		union {
// 			struct sockaddr addr;
// 			struct sockaddr_in addr_in4;
// 			struct sockaddr_in6 addr_in6;
// 		};
// 		String canonname;
// 		String address;
// 		static const String mSocketTypeNames[SOCK_PACKET+1];
// 		static const String mSocketFamilyNames[PF_MAX];

//         public:
//             AddressInfo(addrinfo *info, const String& hostname);
//             virtual ~AddressInfo(void) {}

//         public:
//             static std::vector<AddressInfo> CollectHosts(const std::vector<String>& hostnames, const String& servent, int inet_family, int socket_type);
//             friend std::ostream& operator<<(std::ostream& stream, const AddressInfo& addrinfo) {
//                 return (stream 	<< "\tName=" << addrinfo.canonname << " "
//                                 << "Flags=\"" << addrinfo.flags << "\" "
//                                 << "Family=\"" << AddressInfo::mSocketFamilyNames[addrinfo.family] << "\" "
//                                 << "Socktype=\"" << AddressInfo::mSocketTypeNames[addrinfo.socktype] << "\" "
//                                 << "Protocol=\"" << getprotobynumber(addrinfo.protocol)->p_name << "\" "
//                                 << "IP-address=\"" << addrinfo.address << "\"");
//             }
// 	};
// const String AddressInfo::mSocketTypeNames[SOCK_PACKET+1] = {
// 	"(null)", "Stream", "Datagram", "Raw", "Sequenced, reliable, connection-based, datagrams",
// 	"Sequenced, reliable, connection-based, datagrams", "Datagram Congestion Control", "(null)",
// 	"(null)", "(null)", "Packet"
// };
// const String AddressInfo::mSocketFamilyNames[PF_MAX] = {
// 	"Unspecified (0)", "Unix pipe (1)", "IPv4 (2)", "AX25 (3)", "IPX (4)", "Appletalk (5)", "NetRom (6)",
// 	"Bridge (7)", "ATMPVC (8)", "X25 (9)", "IPv6", "ROSE (11)", "DECnet (12)", "NETBEUI (13)", "Security (14)",
// 	"Key (15)", "Netlink (16)", "Packet (17)", "ASH (18)", "ECONET (19)", "ATMSVC (20)", "RDS (21)", "SNA (22)",
// 	"IRDA (23)", "PPPOX (24)", "WanPipe (25)", "LLC (26)", "IB (27)", "MPLS (28)", "CAN (29)", "TIPC (30)",
// 	"Bluetooth (31)", "IUCV (32)", "RXRPC (33)", "ISDN (34)", "PHONET (35)", "IEEE802154 (36)", "CAIF (37)",
// 	"ALG (38)", "NFC (39)", "VSOCK (40)", "KCM (41)", "QIPCRTR (42)", "SMC (43)", "XDP (44)", "MCTP (45)"
// };
//     AddressInfo::AddressInfo(addrinfo *info, const String& hostname)
//             : flags(info->ai_flags), family(info->ai_family), socktype(info->ai_socktype), protocol(info->ai_protocol),
//             address_len(info->ai_addrlen), canonname(hostname)
//     {
//         char tmps[100];
//         void *ai_addr = info->ai_addr;
//         address = inet_ntop(family, ai_addr, tmps, info->ai_addrlen);

//         if ( family == AF_INET6 ) {
//             addr_in6 = *reinterpret_cast<struct sockaddr_in6*>(info->ai_addr);

//         } else if ( family == AF_INET ) {
//             addr_in4 = *reinterpret_cast<struct sockaddr_in*>(info->ai_addr);

//         } else {
//             addr = *(info->ai_addr);
//         }
//     }

// std::vector<AddressInfo> AddressInfo::CollectHosts(const std::vector<String>& hostnames, const String& servent, int inet_family, int socket_type) {
//     std::vector<AddressInfo> host_addrs;
//     struct addrinfo addrinfo_hint = {
//         .ai_flags = (AI_V4MAPPED | AI_ADDRCONFIG | AI_CANONIDN),
//         .ai_family = inet_family,
//         .ai_socktype = socket_type
//     };
//     struct addrinfo *addr_info;

//     for ( String hostname : hostnames ) {

//         int getaddrinfo_err = getaddrinfo(hostname.GetText(), servent.GetText(), &addrinfo_hint, &addr_info);
//         if ( getaddrinfo_err == 0 ) {

//             VERBOSE(eMinimalVerbosity, {
//                 for ( struct addrinfo *p = addr_info; p != nullptr; p = p->ai_next ) {
//                     char addr_txt[100];
//                     inet_ntop(p->ai_family, p->ai_addr, addr_txt, p->ai_addrlen);
//                 }
//             });

//             host_addrs.push_back(AddressInfo(addr_info, hostname));
//             freeaddrinfo(addr_info);

//         } else {
//             std::cerr << "Failure: getaddrinfo(" << hostnames[0] << ", " << servent << "): " << gai_strerror(getaddrinfo_err);
//         }
//     }
//     return host_addrs;
// }

// class SocketFactory {
//     public:
//         class Stream {
//             int sd;
//             StreamIPv4(const String& host, const String& port) {
//                 struct servent *serv = getservbyname(host.GetText(), "tcp");
//                 if ( (sd = socket(AF_INET, SOCK_STREAM, 0)) > 0 ) {

//                 }
//             }
//             int send(const String& message) {
//                 return ::send(sd, message.GetText(), message.GetLength(), 0);
//             }
//             void receive(String& message) {
//                 char tmps[65536];
//                 size_t bytes = ::recv(sd, tmps, sizeof(tmps), 0);
//                 message = String(tmps, 0, bytes);
//             }
//         };
//         class Datagram {
//             int sd;
//             Datagram(const String& host, const String& port) {

//             }
//         };

//     public:

//     public:
//         void Generate(int af_family, int socket_type, const String& hostname, const String& servent) {
//             struct addrinfo addrinfo_hint = {
//                 .ai_flags = (AI_V4MAPPED | AI_ADDRCONFIG | AI_CANONIDN),
//                 .ai_family = af_family,
//                 .ai_socktype = socket_type
//             };
//             struct addrinfo *addr_info;
//             int getaddrinfo_err = getaddrinfo(hostname.GetText(), servent.GetText(), &addrinfo_hint, &addr_info);
//             if ( getaddrinfo_err == 0 ) {
//         }
//     };

#define LISTENER_PORT   3001
#define LISTENER_ADDR   "127.0.0.1"
pthread_t tid;
int main(int cnt, char *args[]) {
    ClientPort *port;

    if ( cnt > 1 ) {
        port = new ClientPort(AF_INET, atoi(args[1]), LISTENER_ADDR);
    } else {
        port = new ClientPort(AF_INET, LISTENER_PORT, LISTENER_ADDR);
    }

    pthread_attr_setdetachstate(&p_attr, PTHREAD_CREATE_DETACHED);
    pthread_create(&tid, &p_attr, receiver, port);
    sender(port);
    return 0;
}
