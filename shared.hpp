#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <queue>

#define ADDRLEN_FROM_FAMILY(af_family) (af_family == AF_INET? sizeof(struct sockaddr_in): sizeof(struct sockaddr_in6))

typedef unsigned char byte;
enum PegboardState: byte { eUndefined, eSent, eReceived_okay, eReceived_fail }; // <-- force each element to be byte-size

uint32_t mPacketNum = 0;

struct PingPacket {
	uint16_t 		packet_num;
	size_t   		packet_size;
	time_t	 		timestamp;
	uint16_t 		checksum;
	PegboardState 	state;
	char     		buffer[]; 	// <-- an old-C trick: you can actually leave the last element (which must be an
								//		array) without a size, making it possible to have a dynamically sized struct.
	PingPacket(void): packet_num(0), packet_size(sizeof(PingPacket)), timestamp(0), checksum(0), state(eUndefined) {}

	public:
		static PingPacket* duplicate(PingPacket *packet) {
			void *ptr = new char[packet->packet_size];
			PingPacket *new_packet = reinterpret_cast<PingPacket*>(ptr);
			*new_packet = *packet;
			return new_packet;
		}

		uint16_t Checksum(void *data, int len) {
			uint16_t *buf = (uint16_t*)data, result;
			uint32_t sum = 0;
			for ( sum = 0; len > 1; len -= 2 ) {
				sum += *buf++;
			}
			if ( len == 1 ) {
				sum += *(uint8_t *)buf;
			}
			sum = (sum >> 16) + (sum & 0xFFFF);
			sum += (sum >> 16);
			result = -sum;
			return result;
		}

		void init(PegboardState state, size_t size) {
			this->checksum = 0;
			this->packet_num = mPacketNum++;
			this->timestamp = time(nullptr);
			this->packet_size = size;
			this->state = eSent;
			for ( uint i = 0; i < size - sizeof(PingPacket); i++ ) {  // <-- a little old-C trick: since buffer[] was never given a size, its size is zero
				this->buffer[i] = random() % 257;
			}
			this->checksum = Checksum(this, size);
		}
};

struct sockaddr* ComposeUniversalListener(int af_family, uint16_t portnum) {
	struct sockaddr *addr = nullptr;
	if ( af_family == AF_INET ) {
		struct sockaddr_in *addr_in = new struct sockaddr_in;
		addr_in->sin_family = (sa_family_t)af_family;
		addr_in->sin_port = htons(portnum);
		addr_in->sin_addr = { .s_addr = 0 };
		addr = reinterpret_cast<struct sockaddr*>(addr_in);

	} else if ( af_family == AF_INET6 ) {
		struct sockaddr_in6* addr_in6 = new struct sockaddr_in6;
		addr_in6->sin6_family = (sa_family_t)af_family;
		addr_in6->sin6_port = htons(portnum);
		addr_in6->sin6_flowinfo = 0;
		addr_in6->sin6_addr = { .__in6_u = { .__u6_addr32 = {0,0,0,0}}};
		addr_in6->sin6_scope_id = 0;
		addr = reinterpret_cast<struct sockaddr*>(addr_in6);
	}
	return addr;
}

struct QueueElement {
	uint priority;
	PingPacket *packet;

//--- con-/de-structors
	QueueElement(void): priority(0), packet(nullptr) {}
	QueueElement(uint priority, PingPacket *packet): priority(priority), packet(packet) {}
	QueueElement(const QueueElement& element): priority(element.priority) {
		packet = PingPacket::duplicate(packet);
	}

	virtual ~QueueElement(void) {
		delete packet;
		packet = nullptr;
	}

	bool operator<(const QueueElement& element) {
		return priority < element.priority;
	}
};

uint8_t *GetInternetAddress(struct sockaddr *saddr) {
    return  (saddr->sa_family == AF_INET?
                        (uint8_t*)&(reinterpret_cast<struct sockaddr_in*>(saddr)->sin_addr.s_addr):
                    (saddr->sa_family == AF_INET6?
                        reinterpret_cast<struct sockaddr_in6*>(saddr)->sin6_addr.__in6_u.__u6_addr8:
                            nullptr)
            );
}
