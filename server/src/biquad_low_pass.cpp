#include <cmath>
#include "biquad_low_pass.h"

BiquadLowPass3D::BiquadLowPass3D(double sample_rate_hz, double cutoff_hz, double q) {
   configure(sample_rate_hz, cutoff_hz, q);
   reset();
}

void BiquadLowPass3D::configure(double sample_rate_hz, double cutoff_hz, double q) {
   const double kPi = 3.14159265358979323846;
   double omega = 2.0 * kPi * cutoff_hz / sample_rate_hz;
   double sn = sin(omega);
   double cs = cos(omega);
   double alpha = sn / (2.0 * q);

   double b0 = (1.0 - cs) * 0.5;
   double b1 = 1.0 - cs;
   double b2 = (1.0 - cs) * 0.5;
   double a0 = 1.0 + alpha;
   double a1 = -2.0 * cs;
   double a2 = 1.0 - alpha;

   m_b0 = b0 / a0;
   m_b1 = b1 / a0;
   m_b2 = b2 / a0;
   m_a1 = a1 / a0;
   m_a2 = a2 / a0;
}

void BiquadLowPass3D::reset(double x0, double y0, double z0) {
   m_x.reset(x0);
   m_y.reset(y0);
   m_z.reset(z0);
   m_initialized = false;
}

Point BiquadLowPass3D::update(const Point &raw) {
   if (!m_initialized) {
      m_x.reset(raw.x);
      m_y.reset(raw.y);
      m_z.reset(raw.z);
      m_initialized = true;
   }

   Point out;
   
   out.t = raw.t;
   out.x = m_x.step(raw.x, m_b0, m_b1, m_b2, m_a1, m_a2);
   out.y = m_y.step(raw.y, m_b0, m_b1, m_b2, m_a1, m_a2);
   out.z = m_z.step(raw.z, m_b0, m_b1, m_b2, m_a1, m_a2);

   return out;
}
