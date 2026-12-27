#pragma once

#include "types.h"

/// @brief function that encodes point into buffer with flag information
/// @param [in] point - input point
/// @param [out] buf - serialized buffer
/// @param [in] flags - flag into serialize buffer
/// @return size of buffer (namely SPLINE_WIRE_SIZE)
int encode(const Point &point, uint8_t *buf, const uint8_t flags);
/// @brief function that decodes buffer with flag information into point
/// @param [in] buf - serialized buffer
/// @param [in] buf_len - length of buffer
/// @param [out] point - output point
/// @param [out] flags - flag into serialize buffer
/// @return 0 if decoding is succeed, otherwise negative number
int decode(const uint8_t *buf, const uint8_t buf_len, Point &point, uint8_t &flags);
