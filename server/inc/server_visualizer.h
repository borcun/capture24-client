#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>
#include "spline_type.h"

struct GLFWwindow;

struct NetEndpoint {
   std::string ip;
   int port;
};

class ServerVisualizer {
public:
   /// @brief Constructs the server visualizer with window dimensions, title, and scrolling plot buffer limits.
   /// @param width Initial window width in pixels.
   /// @param height Initial window height in pixels.
   /// @param title Window title text displayed in the title bar.
   /// @param window_samples Maximum number of samples retained in the dual ring buffer.
   /// @param window_seconds Visible time span in seconds along the X-axis.
   ServerVisualizer(int width, int height, const std::string &title,
                    int window_samples = 1000, double window_seconds = 10.0);

   /// @brief Destroys the visualizer and ensures GLFW/ImGui/ImPlot resources are released.
   ~ServerVisualizer();

   /// @brief Deleted copy constructor to prevent duplicating OpenGL/GLFW window ownership.
   /// @param other Source instance (deleted).
   ServerVisualizer(const ServerVisualizer &) = delete;

   /// @brief Deleted copy assignment operator to prevent duplicating OpenGL/GLFW window ownership.
   /// @param other Source instance (deleted).
   /// @return Reference to this instance (deleted).
   ServerVisualizer &operator=(const ServerVisualizer &) = delete;

   /// @brief Initializes GLFW, OpenGL context, Dear ImGui, and ImPlot states.
   /// @return True if initialization succeeded, false otherwise.
   bool init();

   /// @brief Thread-safely pushes a pair of raw and low-pass filtered 3-axis samples into the ring buffer.
   /// @param raw Unfiltered 3-axis sample received from the CoAP client.
   /// @param filtered Processed 3-axis sample after applying the biquad low-pass filter.
   void pushSample(const Point &raw, const Point &filtered);

   /// @brief Marks that an end-of-stream packet was received from the CoAP client.
   void notifyEndOfStream();

   /// @brief Updates the CoAP socket bind status and optional diagnostic message displayed in the UI.
   /// @param bound True if the CoAP endpoint is actively bound, false on error or unbound state.
   /// @param error_msg Optional diagnostic text describing why binding failed.
   void setCoapBindStatus(bool bound, const std::string &error_msg = "");

   /// @brief Updates the UDP forwarder status and optional diagnostic message displayed in the UI.
   /// @param active True if the UDP forwarder socket is open and ready, false otherwise.
   /// @param error_msg Optional diagnostic text describing why opening the UDP socket failed.
   void setUdpForwardStatus(bool active, const std::string &error_msg = "");

   /// @brief Checks whether the user has closed the window or requested application shutdown.
   /// @return True if stop/exit was requested, false otherwise.
   bool isStopRequested() const;

   /// @brief Checks whether the biquad low-pass filter is currently enabled in the UI.
   /// @return True if filtering is active, false if bypassed.
   bool isFilterEnabled() const;

   /// @brief Retrieves the currently selected low-pass filter cutoff frequency.
   /// @return Cutoff frequency in Hz.
   double getCutoffHz() const;

   /// @brief Atomically reads and clears any pending request to reset the biquad filter delay states.
   /// @return True if a filter reset was requested since the last check, false otherwise.
   bool consumeFilterResetRequest();

   /// @brief Atomically consumes a pending CoAP port bind/rebind request.
   /// @param out_port Output integer populated with the requested CoAP UDP port.
   /// @return True if a new bind request was pending, false otherwise.
   bool consumeCoapBindRequest(int &out_port);

   /// @brief Atomically consumes a pending UDP forwarder reconfiguration request and outputs the target endpoint.
   /// @param out_ep Output structure populated with the requested UDP destination IP and port.
   /// @return True if a new UDP forwarder update was pending, false otherwise.
   bool consumeUdpForwardRequest(NetEndpoint &out_ep);

   /// @brief Retrieves the currently configured CoAP server bind port.
   /// @return Active CoAP UDP port number.
   int getCoapPort() const;

   /// @brief Thread-safely retrieves the currently configured UDP forwarder destination IP and port.
   /// @return Copy of the active UDP forwarder NetEndpoint configuration.
   NetEndpoint getUdpEndpoint() const;

   /// @brief Enters the blocking main UI rendering loop until the window is closed.
   void run();

private:
   struct DualRingBuffer {
      int max_size;
      int offset;
      int count;
      std::vector<double> t;
      std::vector<double> raw_x, raw_y, raw_z;
      std::vector<double> flt_x, flt_y, flt_z;

      /// @brief Allocates fixed-capacity storage vectors for timestamps, raw samples, and filtered samples.
      /// @param capacity Maximum number of samples retained in the ring buffer.
      explicit DualRingBuffer(int capacity);

      /// @brief Appends a raw/filtered sample pair, overwriting the oldest entry when at capacity.
      /// @param raw Unfiltered 3-axis sample.
      /// @param flt Filtered 3-axis sample.
      void add(const Point &raw, const Point &flt);
   };

   /// @brief Tears down ImPlot, Dear ImGui, and the GLFW window context.
   void shutdown();

   /// @brief Copies incoming sample pairs from the shared ring buffer into contiguous render-thread vectors.
   void syncPlotBuffers();

   /// @brief Renders the top network configuration bar for CoAP port and UDP forwarder IP/port settings.
   void renderNetworkBar();

   /// @brief Renders a single complete ImGui/ImPlot frame and swaps display buffers.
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

   // CoAP bind port (binds on 0.0.0.0 / INADDR_ANY)
   int m_coap_port_input;
   int m_active_coap_port;
   std::string m_coap_status_msg;

   // UDP forwarder target IP & port
   char m_udp_ip_buf[64];
   int m_udp_port_input;
   NetEndpoint m_active_udp_ep;
   std::string m_udp_status_msg;

   float m_cutoff_ui;
   bool m_show_raw;
   bool m_show_filtered;

   std::atomic<uint64_t> m_packets_received{0};
   std::atomic<bool> m_eos_received{false};
   std::atomic<bool> m_stop_requested{false};
   std::atomic<bool> m_filter_enabled{true};
   std::atomic<double> m_cutoff_hz{15.0};
   std::atomic<bool> m_reset_filter{false};

   std::atomic<bool> m_coap_bind_requested{true};
   std::atomic<bool> m_coap_bound{false};
   std::atomic<bool> m_udp_apply_requested{true};
   std::atomic<bool> m_udp_active{false};
};
