#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>
#include "spline_type.h"

struct GLFWwindow;

class ServerVisualizer {
 public:
   ServerVisualizer(int width, int height, const std::string &title,
                    int window_samples = 1000, double window_seconds = 10.0);
   ~ServerVisualizer();

   ServerVisualizer(const ServerVisualizer &) = delete;
   ServerVisualizer &operator=(const ServerVisualizer &) = delete;

   bool init();

   // Called from CoAP network thread on each received packet
   void pushSample(const Point &raw, const Point &filtered);
   void notifyEndOfStream();

   bool isStopRequested() const;
   bool isFilterEnabled() const;
   double getCutoffHz() const;
   bool consumeFilterResetRequest();

   // Blocking UI loop on main thread
   void run();

 private:
   struct DualRingBuffer {
      int max_size;
      int offset;
      int count;
      std::vector<double> t;
      std::vector<double> raw_x, raw_y, raw_z;
      std::vector<double> flt_x, flt_y, flt_z;

      explicit DualRingBuffer(int capacity);
      void add(const Point &raw, const Point &flt);
   };

   void shutdown();
   void syncPlotBuffers();
   void renderFrame();

   int m_width;
   int m_height;
   std::string m_title;
   int m_window_samples;
   double m_window_seconds;

   GLFWwindow *m_window;
   bool m_initialized;

   mutable std::mutex m_mtx;
   DualRingBuffer m_ring;
   DualRingBuffer m_local_ring;

   std::vector<double> m_t;
   std::vector<double> m_raw_x, m_raw_y, m_raw_z;
   std::vector<double> m_flt_x, m_flt_y, m_flt_z;

   float m_cutoff_ui;
   bool m_show_raw;
   bool m_show_filtered;

   std::atomic<uint64_t> m_packets_received{0};
   std::atomic<bool> m_eos_received{false};
   std::atomic<bool> m_stop_requested{false};
   std::atomic<bool> m_filter_enabled{true};
   std::atomic<double> m_cutoff_hz{15.0};
   std::atomic<bool> m_reset_filter{false};
};
