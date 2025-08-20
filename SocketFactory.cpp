#include "SocketFactory.hpp"

    const String SocketFactory::SocketInterface::mSocketTypeNames[SOCK_PACKET+1] = {
        "(null)", "Stream", "Datagram", "Raw", "Sequenced, reliable, connection-based, datagrams",
        "Sequenced, reliable, connection-based, datagrams", "Datagram Congestion Control", "(null)",
        "(null)", "(null)", "Packet"
    };
    const String SocketFactory::SocketInterface::mSocketFamilyNames[PF_MAX] = {
        "Unspecified (0)", "Unix pipe (1)", "IPv4 (2)", "AX25 (3)", "IPX (4)", "Appletalk (5)", "NetRom (6)",
        "Bridge (7)", "ATMPVC (8)", "X25 (9)", "IPv6", "ROSE (11)", "DECnet (12)", "NETBEUI (13)", "Security (14)",
        "Key (15)", "Netlink (16)", "Packet (17)", "ASH (18)", "ECONET (19)", "ATMSVC (20)", "RDS (21)", "SNA (22)",
        "IRDA (23)", "PPPOX (24)", "WanPipe (25)", "LLC (26)", "IB (27)", "MPLS (28)", "CAN (29)", "TIPC (30)",
        "Bluetooth (31)", "IUCV (32)", "RXRPC (33)", "ISDN (34)", "PHONET (35)", "IEEE802154 (36)", "CAIF (37)",
        "ALG (38)", "NFC (39)", "VSOCK (40)", "KCM (41)", "QIPCRTR (42)", "SMC (43)", "XDP (44)", "MCTP (45)"
    };

    pthread_attr_t SocketFactory::mThreadAttributes;

    void SocketFactory::Initialize(void) {
        static pthread_mutex_t InitializeLock = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
        static bool executed = false;

        pthread_mutex_lock(&InitializeLock);
        if ( !executed ) {
            pthread_attr_setdetachstate(&mThreadAttributes, PTHREAD_CREATE_DETACHED);
        }
        pthread_mutex_unlock(&InitializeLock);
    }

    SocketFactory::SocketAddressUnion::SocketAddressUnion(void) {
        memset(this, 0, sizeof(*this));
    }

    SocketFactory::SocketAddressUnion::SocketAddressUnion(sa_family_t af_family, in_port_t portnum, const String& address) {
        if ( af_family == AF_INET ) {
            addr_in4.sin_port = htons(portnum);
            if ( !address.IsEmpty() ) {
                inet_pton(af_family, address.GetText(), &addr_in4.sin_addr.s_addr);
            }

        } else if ( af_family == AF_INET ) {
            addr_in6.sin6_port = htons(portnum);
            if ( !address.IsEmpty() ) {
                inet_pton(af_family, address.GetText(), &addr_in6.sin6_addr.__in6_u.__u6_addr8);
            }

        } else { THROW_ERROR("Expecting AF_INET or AF_INET6 but got %d", af_family); }
    }

    SocketFactory::SocketAddressUnion::SocketAddressUnion(sa_family_t af_family, const String& service, const String& address)
                    : SocketAddressUnion(af_family, getservbyname(service.GetText(), nullptr)->s_port, address) {}

    int SocketFactory::SocketAddressUnion::GetFamily(void) const  {
        return addr.sa_family;
    }

    char *SocketFactory::SocketAddressUnion::GetAddress(void) const {
        return (addr.sa_family == AF_INET?
                    (char*)&addr_in4.sin_addr.s_addr:
                    (char*)addr_in6.sin6_addr.__in6_u.__u6_addr8);
    }

    size_t SocketFactory::SocketAddressUnion::GetSize(void) const {
        return (addr.sa_family == AF_INET? sizeof(struct sockaddr_in): sizeof(struct sockaddr_in6));
    }

    SocketFactory::SocketAddressUnion SocketFactory::SocketAddressUnion::GetAddressInfo(int af_family, bool is_stream, const String& host, const String& service) {
        struct addrinfo *info;
        struct addrinfo hints = {
            .ai_flags = (AI_V4MAPPED | AI_ADDRCONFIG),
            .ai_family = af_family,
            .ai_socktype = (is_stream? SOCK_STREAM: SOCK_DGRAM),
            .ai_protocol = 0

        };
        int err = getaddrinfo(host.GetText(), service.GetText(), &hints, &info);
        if ( err == 0 ) {
            char tmps[30];
            String address(inet_ntop(af_family, info->ai_addr, tmps, sizeof(tmps)));
            uint16_t portnum = getservbyname(service.GetText(), (is_stream? "tcp": "udp"))->s_port;
            SocketAddressUnion socket_address(af_family, portnum, address);
            freeaddrinfo(info);
            return socket_address;

        } else {
            THROW_ERROR("Error: getaddrinfo(%s, %s, hints, info)", host.GetText(), service.GetText());
        }
    }

    SocketFactory::StreamingClient::~StreamingClient(void) {
        shutdown(sd, SHUT_RDWR);
        close(sd);
    }

    String SocketFactory::StreamingClient::Receive(void) {
        char tmps[65536];
        int bytes = ::recv(sd, tmps, sizeof(tmps), 0);
        if ( bytes < 0 ) {
            THROW_ERROR("recv() error: %s", strerror(errno));
        }
        return String(tmps, 0, bytes);
    }
    ssize_t SocketFactory::StreamingClient::Send(const String& message) const {
        int bytes = ::send(sd, message.GetText(), message.GetLength(), 0);
        if ( bytes < 0 ) {
            THROW_ERROR("send() error: %s", strerror(errno));
        }
        return bytes;
    }

    SocketFactory::StreamingServer::StreamingServer(int sd, void *(*receiver)(void *arg), void *(*sender)(void *arg))
            : StreamingClient(sd), receiver(receiver), sender(sender) {
        pthread_create(&receiver_tid, &mThreadAttributes, receiver, &sd);
        pthread_create(&receiver_tid, &mThreadAttributes, sender, &sd);
    }

    SocketFactory::DatagramSocket::~DatagramSocket(void) {
        shutdown(sd, SHUT_RDWR);
        close(sd);
    }

    String SocketFactory::DatagramSocket::Receive(void) {
        char tmps[65536];
        socklen_t socklen = sizeof(address);
        int bytes = ::recvfrom(sd, tmps, sizeof(tmps), 0, &address.addr, &socklen);
        if ( bytes < 0 ) {
            THROW_ERROR("recvfrom() error: %s", strerror(errno));
        }
        return String(tmps, 0, bytes);
    }

    ssize_t SocketFactory::DatagramSocket::Send(const String& message) const {  // <-- what if the message is too long? how to determine the message max size?
        socklen_t socklen = sizeof(address);
        uint to_send_count = message.GetLength();
        const char *tmps = message.GetText();
        size_t sent_count = 0;
        while ( to_send_count > 0 ) {
            const uint PACKET_SIZE = 32768;
            int bytes = min(PACKET_SIZE, to_send_count);
            bytes = ::sendto(sd, tmps, bytes, 0, &address.addr, socklen);
            if ( bytes < 0 ) {
                THROW_ERROR("sendto() error: %s", strerror(errno));
            }
            to_send_count -= bytes;
            tmps += bytes;
        }
        return sent_count;
    }

    const SocketFactory::SocketAddressUnion* SocketFactory::DatagramSocket::GetSourceAddress(void) const { return &address; }

    SocketFactory::SocketInterface* SocketFactory::GenerateSocket(const String& host, const String& service, int af_family, bool is_stream) {
        struct addrinfo *info;
        struct addrinfo hints = {
            .ai_flags = (AI_V4MAPPED | AI_ADDRCONFIG),
            .ai_family = af_family,
            .ai_socktype = (is_stream? SOCK_STREAM: SOCK_DGRAM)
        };
//refactor
        int err = getaddrinfo(host.GetText(), service.GetText(), &hints, &info);
        if ( err == 0 ) {
            int sd;
            if ( (sd = socket(info->ai_family, info->ai_socktype, 0)) > 0 ) {
                if ( info->ai_socktype == SOCK_STREAM ) {
                    if ( connect(sd, info->ai_addr, info->ai_addrlen) == 0 ) {
                        return new StreamingClient(sd);

                    } else {
                        shutdown(sd, SHUT_RDWR);
                        close(sd);
                        THROW_ERROR("connect(%d, %d, %d) error: %s", sd, info->ai_addr, info->ai_addrlen, gai_strerror(err));
                    }
                } else {
                    return new DatagramSocket(sd);
                }

            } else { THROW_ERROR("socket(%d, %d, 0) error: %s", info->ai_family, info->ai_socktype, strerror(err)); }
            freeaddrinfo(info);

        } else { THROW_ERROR("getaddrinfo(%s, %s, hints, info) error: %s", host.GetText(), service.GetText(), gai_strerror(err)); }
    }

    SocketFactory::SocketInterface* SocketFactory::GenerateServerSocket(const String& service, int af_family, bool is_stream, void *(*receiver)(void*), void *(*sender)(void*), const String& host_ip) {
        int sd;
        int socktype = (is_stream? SOCK_STREAM: SOCK_DGRAM);
        if ( (sd = socket(af_family, socktype, 0)) > 0 ) {
            SocketFactory::SocketAddressUnion socket_address = SocketFactory::SocketAddressUnion::GetAddressInfo(af_family, socktype, host_ip.GetText(), service.GetText());
            if ( socktype == SOCK_STREAM ) {
                struct servent *servent = getservbyname(service.GetText(), (socktype == SOCK_STREAM? "TCP": "UDP"));
                SocketAddressUnion socket_address(af_family, servent->s_port, host_ip);

                if ( bind(sd, &socket_address.addr, socket_address.GetSize()) == 0 ) {
                    const int LISTENING_QUEUE = 5;
                    if ( listen(sd, LISTENING_QUEUE) == 0 ) {
                        return new StreamingServer(sd, receiver, sender);

                    } else {
                        shutdown(sd, SHUT_RDWR);
                        close(sd);
                        THROW_ERROR("listen(%d, %d) error: %s", sd, LISTENING_QUEUE, strerror(errno));
                    }

                } else {
                    shutdown(sd, SHUT_RDWR);
                    close(sd);
                    THROW_ERROR("bind(%d, %d, %d) error: %s", sd, socket_address.addr_in4, socket_address.addr_in4, strerror(errno));
                }
            } else {
                return new DatagramSocket(sd);
            }

        } else { THROW_ERROR("socket(%d, %d, 0) error: %s", af_family, (is_stream? SOCK_STREAM: SOCK_DGRAM), strerror(errno)); }
    }

