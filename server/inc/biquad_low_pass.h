#pragma once

#include "spline_type.h"

class BiquadLowPass3D {
 public:
   BiquadLowPass3D(double sample_rate_hz, double cutoff_hz, double q = 0.70710678);
   void configure(double sample_rate_hz, double cutoff_hz, double q = 0.70710678);
   void reset(double x0 = 0.0, double y0 = 0.0, double z0 = 0.0);
   Point update(const Point &raw);
   
 private:
   struct AxisState {
      double z1 = 0.0;
      double z2 = 0.0;

      void reset(double val) {
         // Steady-state initialization prevents startup transient spike
         z1 = val;
         z2 = val;
      }

      // Direct Form II Transposed
      double step(double in, double b0, double b1, double b2, double a1, double a2) {
         double out = b0 * in + z1;
         z1 = b1 * in - a1 * out + z2;
         z2 = b2 * in - a2 * out;
         return out;
      }
   };

   double m_b0 = 1.0, m_b1 = 0.0, m_b2 = 0.0;
   double m_a1 = 0.0, m_a2 = 0.0;
   bool m_initialized = false;
   AxisState m_x, m_y, m_z;
};
