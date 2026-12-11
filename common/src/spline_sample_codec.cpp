#include "spline_type.h"
#include <cstring>
#include <iostream>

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
  memset(buf, 0x00, SPLINE_WIRE_SIZE);

  if (nullptr == buf) {
    return -1;
  }

  buf[0] = SPLINE_MAGIC_0;
  buf[1] = SPLINE_MAGIC_1;
  buf[2] = SPLINE_PROTOCOL_VERSION;
  buf[3] = flags;

  writeDoubleBE(&buf[4],  point.t);
  writeDoubleBE(&buf[12], point.x);
  writeDoubleBE(&buf[20], point.y);
  writeDoubleBE(&buf[28], point.z);

  return SPLINE_WIRE_SIZE;
}

bool decode(const uint8_t *payload, const uint8_t length, Point &point, uint8_t &flags) {
  if (payload == nullptr || length != SPLINE_WIRE_SIZE) {
    std::cerr << "CoAP Sample Decode Error: Expected " << SPLINE_WIRE_SIZE << " bytes.\n";
    return false;
  }

  if (payload[0] != SPLINE_MAGIC_0 || payload[1] != SPLINE_MAGIC_1 || payload[2] != SPLINE_PROTOCOL_VERSION) {
      std::cerr << "CoAP Sample Decode Error: Invalid header or version.\n";
      return false;
  }

  flags = payload[3];
  point.t = readDoubleBE(&payload[4]);
  point.x = readDoubleBE(&payload[12]);
  point.y = readDoubleBE(&payload[20]);
  point.z = readDoubleBE(&payload[28]);

  return true;
}
