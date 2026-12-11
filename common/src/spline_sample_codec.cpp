#include "spline_type.h"
#include <cstring>
#include <iostream>

/// @attention use big endian for codec functions

static void writeDoubleBE(uint8_t *dst, const double src) {
  uint64_t bits = 0U;
  
  memcpy(&bits, &src, sizeof(double));
  
  for (int i = 7; i >= 0; --i) {
    dst[i] = static_cast<uint8_t>(bits & 0xFFU);
    bits >>= 8;
  }

  return;
}

static double readDoubleBE(const uint8_t *src) {
  uint64_t bits = 0U;
  
  for (int i = 0; i < 8; ++i) {
    bits = (bits << 8) | static_cast<uint64_t>(src[i]);
  }
  
  double val = 0.0;
  memcpy(&val, &bits, sizeof(double));
  
  return val;
}

int encode(const Point &point, uint8_t *buf, const uint8_t flags) {    
  memset(buf, 0x00, CAPTURE24_WIRE_SIZE);

  if (nullptr == buf) {
     std::cerr << "could not encode point into null buffer" << std::endl;
     return -1;
  }

  buf[0] = COAP_MAGIC_0;
  buf[1] = COAP_MAGIC_1;
  buf[2] = COAP_PROTOCOL_VERSION;
  buf[3] = flags;

  writeDoubleBE(&buf[4],  point.t);
  writeDoubleBE(&buf[12], point.x);
  writeDoubleBE(&buf[20], point.y);
  writeDoubleBE(&buf[28], point.z);

  return CAPTURE24_WIRE_SIZE;
}

bool decode(const uint8_t *buf, const uint8_t buf_len, Point &point, uint8_t &flags) {
  if (buf == nullptr || buf_len != CAPTURE24_WIRE_SIZE) {
    std::cerr << "could not decode buffer: expected " << CAPTURE24_WIRE_SIZE << " bytes.\n";
    return false;
  }

  if (buf[0] != COAP_MAGIC_0 || buf[1] != COAP_MAGIC_1 || buf[2] != COAP_PROTOCOL_VERSION) {
      std::cerr << "could not decode buffer: invalid header or version.\n";
      return false;
  }

  flags = buf[3];
  point.t = readDoubleBE(&buf[4]);
  point.x = readDoubleBE(&buf[12]);
  point.y = readDoubleBE(&buf[20]);
  point.z = readDoubleBE(&buf[28]);

  return true;
}
