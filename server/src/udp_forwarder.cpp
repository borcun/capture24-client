#include <cstddef>
#include <cstring>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include "udp_forwarder.h"

UDPForwarder::UDPForwarder() : m_fd(-1)
{}

UDPForwarder::~UDPForwarder() {
   closeSocket();
}


bool  UDPForwarder::open(const char *dest_ip, uint16_t dest_port) {
   closeSocket();

   m_fd = socket(AF_INET, SOCK_DGRAM, 0);
   if (m_fd < 0) {
      return false;
   }

   sockaddr_in addr {};
   addr.sin_family = AF_INET;
   addr.sin_port = htons(dest_port);
   if (inet_pton(AF_INET, dest_ip, &addr.sin_addr) <= 0) {
      closeSocket();
      return false;
   }

   // Pre-bind destination so send() avoids per-packet route lookups
   if (connect(m_fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) {
      closeSocket();
      return false;
   }

   return true;
}

void  UDPForwarder::closeSocket() {
   if (m_fd >= 0) {
      close(m_fd);
      m_fd = -1;
   }
}

bool UDPForwarder::sendNonBlocking(const void *data, size_t len) const {
   if (m_fd < 0 || data == nullptr || len == 0U) {
      return false;
   }
   ssize_t sent = send(m_fd, data, len, MSG_DONTWAIT);
   return (sent == static_cast<ssize_t>(len));
}
