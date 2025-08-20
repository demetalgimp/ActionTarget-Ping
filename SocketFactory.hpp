#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <bits/sockaddr.h>
#include <netinet/in.h>
#include <netdb.h>
#include "String.hpp"

using namespace Tools;
#define THROW_ERROR(fmt,...) { \
                                char tmps[1024]; \
                                snprintf(tmps, sizeof(tmps), "%s[%d]:" fmt, __FUNCTION__, __LINE__, __VA_ARGS__); \
                                throw String(tmps); \
                             }

template<typename T> T min(T t1, T t2) {
    return ( t1 < t2? t1: t2 );
}

class SocketFactory {
    private:
        static pthread_attr_t mThreadAttributes;

    private:
        void Initialize(void);

    public:
        union SocketAddressUnion {
            struct sockaddr addr;
            struct sockaddr_in addr_in4;
            struct sockaddr_in6 addr_in6;
            SocketAddressUnion(void);
            SocketAddressUnion(sa_family_t af_family, in_port_t portnum, const String& address = "");
            SocketAddressUnion(sa_family_t af_family, const String& service, const String& address = "");
            // SocketAddressUnion(sa_family_t af_family, in_port_t portnum, const char *address = nullptr);
            // SocketAddressUnion(sa_family_t af_family, const String& service, const char *address = nullptr);

            int    GetFamily(void) const;
            char  *GetAddress(void) const;
            size_t GetSize(void) const;
            static SocketAddressUnion GetAddressInfo(int af_family, bool is_stream, const String& host, const String& service);
        };

        class SocketInterface {
            protected:
                int sd;
            public:
                SocketInterface(int sd): sd(sd){}

            public:
                virtual String Receive(void) = 0;
                virtual ssize_t Send(const String& message) const = 0;

            public:
                static const String mSocketTypeNames[SOCK_PACKET+1];
                static const String mSocketFamilyNames[PF_MAX];
        };

        class StreamingClient: public SocketInterface {
            public:
                StreamingClient(int sd): SocketInterface(sd) {}
                virtual ~StreamingClient(void);

            public:
                virtual String Receive(void);
                virtual ssize_t Send(const String& message) const;
        };
        class StreamingServer: public StreamingClient {
            private:
                void *(*receiver)(void *arg);
                pthread_t receiver_tid;
                void *(*sender)(void *arg);
                pthread_t sender_tid;

            public:
                StreamingServer(int sd, void *(*receiver)(void *), void *(*sender)(void *));
        };
        class DatagramSocket: public SocketInterface {
            private:
                SocketAddressUnion address;

            public:
                DatagramSocket(int sd): SocketInterface(sd) {}
                virtual ~DatagramSocket(void);

            public:
                virtual String Receive(void);
                virtual ssize_t Send(const String& message) const;

            public:
                const SocketAddressUnion* GetSourceAddress(void) const;
        };

    public:
        static SocketInterface* GenerateSocket(const String& host, const String& service, int af_family, bool is_stream);
        static SocketInterface* GenerateServerSocket(const String& service, int af_family, bool is_stream, void *(*receiver)(void *arg), void *(*sender)(void *arg), const String& host_ip = "0.0.0.0");
};


int main(int cnt, char *args[]) {
    SocketFactory::SocketInterface *socket = SocketFactory::GenerateSocket("127.0.0.1", "8080", AF_INET, false);
}