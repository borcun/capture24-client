#pragma once

#include <cstdint>

class UDPForwarder {
 public:
   UDPForwarder();
   ~UDPForwarder();
   UDPForwarder(const UDPForwarder &) = delete;
   UDPForwarder &operator=(const UDPForwarder &) = delete;
   bool open(const char *dest_ip, uint16_t dest_port);
   void closeSocket();
   bool sendNonBlocking(const void *data, size_t len) const;
   
 private:
   int m_fd;
};
