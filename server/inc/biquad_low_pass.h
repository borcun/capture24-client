#pragma once

#include "spline_type.h"

// pi definition
#define BLP_PI_VAL (3.14159265358979323846)

class BiquadLowPass3D {
   // inner class, AxisState
   class AxisState {
   public:
      /// @brief Initializes internal delay states to settle at a steady-state value.
      /// @param [in] val Initial steady-state signal value.
      void reset(const double val);
      /// @brief Processes a single input sample through a Direct Form II Transposed biquad stage.
      /// @param [in] in Raw input sample for the current time step.
      /// @param [in] b0 Feedforward numerator coefficient b0.
      /// @param [in] b1 Feedforward numerator coefficient b1.
      /// @param [in] b2 Feedforward numerator coefficient b2.
      /// @param [in] a1 Normalized feedback denominator coefficient a1.
      /// @param [in] a2 Normalized feedback denominator coefficient a2.
      /// @return Filtered output sample.
      double step(const double in, const double b0, const double b1, const double b2, const double a1, const double a2);
      
   private:
      /// First delay register (z^-1 state)
      double z1 = 0.0;
      /// Second delay register (z^-2 state)
      double z2 = 0.0;
   };
   
public:
   /// @brief Constructs a 3-axis second-order IIR low-pass filter and computes initial coefficients.
   /// @param [in] sample_rate_hz Sampling frequency in Hz.
   /// @param [in] cutoff_hz Low-pass cutoff frequency (-3 dB point) in Hz.
   /// @param [in] q Quality factor (defaults to 1/sqrt(2) for maximally flat Butterworth response).
   BiquadLowPass3D(double sample_rate_hz, double cutoff_hz, double q = 0.70710678);
   /// @brief Recalculates normalized biquad filter coefficients for new frequency parameters.
   /// @param [in] sample_rate_hz Sampling frequency in Hz.
   /// @param [in] cutoff_hz Low-pass cutoff frequency (-3 dB point) in Hz.
   /// @param [in] q Quality factor controlling resonance near the cutoff frequency.
   void configure(double sample_rate_hz, double cutoff_hz, double q = 0.70710678);
   /// @brief Resets all three axis filter states to eliminate startup transient ringing.
   /// @param [in] x0 Initial steady-state value for the X axis.
   /// @param [in] y0 Initial steady-state value for the Y axis.
   /// @param [in] z0 Initial steady-state value for the Z axis.
   void reset(double x0 = 0.0, double y0 = 0.0, double z0 = 0.0);
   /// @brief Applies the low-pass filter to an incoming 3-axis sample while preserving its timestamp.
   /// @param [in] raw Unfiltered input Point containing timestamp and X, Y, Z accelerations.
   /// @return Filtered Point with smoothed X, Y, Z values and original timestamp.
   Point update(const Point &raw);
   
private:
   /// X axis filter state
   AxisState m_x;
   /// Y axis filter state
   AxisState m_y;
   /// Z axis filter state
   AxisState m_z;
   /// Normalized feedforward filter coefficients
   double m_b0 = 1.0, m_b1 = 0.0, m_b2 = 0.0;
   /// Normalized feedback filter coefficients
   double m_a1 = 0.0, m_a2 = 0.0;
   /// Tracks whether filter delay states have been seeded with the first sample
   bool m_initialized = false;
};
