#pragma once

#include <cstdint>

enum Flags {
  FLAG_NONE = 0x00,
  FLAG_END_OF_STREAM = 0x01
};

// 4B header + 4 * 8B doubles
static uint8_t const CAPTURE24_WIRE_SIZE = 36U;
// user-defined CoAP protocol version
static uint8_t const COAP_PROTOCOL_VERSION = 0x01;
// we sign CoAP packages with a few magic number to recognize package easily
static uint8_t const COAP_MAGIC_0 = 0x41;  // 'A'
static uint8_t const COAP_MAGIC_1 = 0x35;  // '5'

/// Capture24 point into single spline that refers to instant IMU data
struct Point {
  double t; // time
  double x; // x point
  double y; // y point
  double z; // z point
};
