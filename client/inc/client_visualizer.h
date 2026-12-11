#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

struct GLFWwindow;

struct EndpointConfig {
   std::string ip;
   int port;
   std::string resource;
};

class TelemetryVisualizer {
 public:
   TelemetryVisualizer(int width, int height, const std::string &title,
                       int window_samples = 1000, double window_seconds = 10.0);
   ~TelemetryVisualizer();

   TelemetryVisualizer(const TelemetryVisualizer &) = delete;
   TelemetryVisualizer &operator=(const TelemetryVisualizer &) = delete;

   bool init();

   void pushSample(double t, double x, double y, double z, const std::string &annotation = "");
   void resetSamples();
   void setStreamFinished(bool finished);
   void setConnected(bool connected, const std::string &error_msg = "");
   void setActiveFile(const std::string &filepath);
   void requestOpenFile(const std::string &filepath);

   bool isStopRequested() const;
   bool isPaused() const;
   bool isConnectRequested() const;
   EndpointConfig getEndpointConfig() const;
   long consumeSeekBytesRequest();
   bool consumeSelectedFile(std::string &out_path);

   void run();

 private:
   struct ScrollingRingBuffer {
      int max_size;
      int offset;
      int count;
      std::vector<double> t;
      std::vector<double> x;
      std::vector<double> y;
      std::vector<double> z;

      explicit ScrollingRingBuffer(int capacity);
      void addPoint(double timestamp, double ax, double ay, double az);
      void clear();
   };

   struct DirEntry {
      std::string name;
      bool is_dir;
      uintmax_t size_bytes;
   };

   void shutdown();
   void syncPlotBuffers();
   void renderFrame();
   void renderEndpointBar();
   void renderFileBrowserModal();
   void renderStatusBanner();
   void refreshDirectory(const std::string &dir_path);

   int m_width;
   int m_height;
   std::string m_title;
   int m_window_samples;
   double m_window_seconds;

   GLFWwindow *m_window;
   bool m_initialized;

   mutable std::mutex m_mtx;
   ScrollingRingBuffer m_ring;
   ScrollingRingBuffer m_local_ring;
   std::vector<double> m_plot_t;
   std::vector<double> m_plot_x;
   std::vector<double> m_plot_y;
   std::vector<double> m_plot_z;
   std::string m_current_annotation; // guarded by m_mtx
   // Endpoint inputs (UI thread edits, protected by m_mtx on connect)
   char m_ip_buf[64];
   int m_port_input;
   char m_resource_buf[128];
   EndpointConfig m_active_endpoint;
   std::string m_conn_error;

   std::string m_active_file;
   std::string m_pending_file;
   bool m_has_pending_file;

   // File browser state (main thread only)
   bool m_open_browser_popup;
   std::string m_current_dir;
   std::vector<DirEntry> m_dir_entries;
   int m_selected_entry_idx;

   std::atomic<uint64_t> m_samples_sent{0};
   std::atomic<bool> m_stream_finished{false};
   std::atomic<bool> m_stop_requested{false};
   std::atomic<bool> m_paused{false};
   std::atomic<bool> m_connect_requested{false};
   std::atomic<bool> m_connected{false};
   std::atomic<long> m_seek_bytes_requested{0};
};
