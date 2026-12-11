#pragma once

#include "spline_type.h"
#include "spline_noise.h"
#define HAVE_SSTREAM
#include "spline.h"

class SplineBuilder {
   /// maximum sample size per spline
   static uint32_t const SPLINE_MAX_SAMPLE_SIZE = 8192U;
   
public:
   SplineBuilder(void);
   virtual ~SplineBuilder();
    
   // Builds 3D splines from a static array of Point structs
   bool build(const Point *points, const uint32_t count);

   // Builds 3D splines from separate static arrays for T, X, Y, Z
   bool build(const double *t_arr, const double *x_arr,
              const double *y_arr, const double *z_arr,
              const uint32_t count);

   // Exports both interpolated curve and original knots to CSV files
   bool exportCSV(const std::string &curve_filename,
                  const std::string &knots_filename,
                  int32_t samples = 200) const;

   /// @brief function that gets points to time parameter
   /// @param [in] t - time parameter
   /// @param [out] point - point onto spline
   /// @return truee if point is returned successfully, otherwise false
   bool evaluate(const double t, Point &point) const;
   /// @brief function that sets standard deviation of noise
   /// @param [in] stddev - standart deviation parameter
   void setNoiseStdDev(const double stddev);
   /// @brief function that print information about axises
   void info() const;
  
private:
   Point m_knots[SPLINE_MAX_SAMPLE_SIZE];
   uint32_t m_knot_count;
   tk::spline m_sx;
   tk::spline m_sy;
   tk::spline m_sz;
   bool m_is_built;
   double m_noise_stddev;
  
   SplineBuilder(const SplineBuilder &other);
   SplineBuilder& operator=(const SplineBuilder &other);
};
