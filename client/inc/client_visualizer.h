#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

// forward declaration for GLFW window
struct GLFWwindow;

struct EndpointConfig {
   std::string ip;
   int port;
   std::string resource;
};

class ClientVisualizer {
public:
   /// @brief Constructs the visualizer with window dimensions, title, and scrolling plot buffer limits.
   /// @param width Initial window width in pixels.
   /// @param height Initial window height in pixels.
   /// @param title Window title text displayed in the title bar.
   /// @param window_samples Maximum number of samples retained in the rolling ring buffer.
   /// @param window_seconds Visible time span in seconds along the X-axis.
   ClientVisualizer(int width, int height, const std::string &title,
                    int window_samples = 1000, double window_seconds = 10.0);
   /// @brief Destroys the visualizer and ensures GLFW/ImGui resources are released.
   virtual ~ClientVisualizer();
   /// @brief Deleted copy constructor to prevent duplicating OpenGL/GLFW window ownership.
   /// @param other Source instance (deleted).
   ClientVisualizer(const ClientVisualizer &other) = delete;
   /// @brief Deleted copy assignment operator to prevent duplicating OpenGL/GLFW window ownership.
   /// @param other Source instance (deleted).
   /// @return Reference to this instance (deleted).
   ClientVisualizer &operator=(const ClientVisualizer &other) = delete;
   /// @brief Initializes GLFW, OpenGL context, Dear ImGui, and ImPlot states.
   /// @return True if initialization succeeded, false otherwise.
   bool init();
   /// @brief Thread-safely pushes a new 3-axis accelerometer sample and optional annotation into the ring buffer.
   /// @param t Sample timestamp in seconds.
   /// @param x X-axis acceleration value (in g).
   /// @param y Y-axis acceleration value (in g).
   /// @param z Z-axis acceleration value (in g).
   /// @param annotation Optional activity or posture label associated with the sample.
   void pushSample(double t, double x, double y, double z, const std::string &annotation = "");
   /// @brief Clears all buffered samples and resets the sample counter and stream state.
   void resetSamples();
   /// @brief Marks whether the active data stream has reached its end.
   /// @param finished True if end-of-stream has been reached, false while streaming or reset.
   void setStreamFinished(bool finished);
   /// @brief Updates the CoAP connection status and records any connection error message.
   /// @param connected True if connected to the CoAP endpoint, false otherwise.
   /// @param error_msg Optional diagnostic message displayed when connection fails.
   void setConnected(bool connected, const std::string &error_msg = "");
   /// @brief Sets the file path currently being streamed for UI display.
   /// @param filepath Path to the active CSV dataset file.
   void setActiveFile(const std::string &filepath);
   /// @brief Queues a file path to be opened and streamed by the worker thread.
   /// @param filepath Path to the CSV dataset file requested to open.
   void requestOpenFile(const std::string &filepath);
   /// @brief Checks whether the user has requested to stop streaming or close the application.
   /// @return True if stop/exit was requested, false otherwise.
   bool isStopRequested() const;
   /// @brief Checks whether data streaming is currently paused by the user.
   /// @return True if streaming is paused, false if running.
   bool isPaused() const;
   /// @brief Checks whether a new CoAP endpoint connection attempt was triggered from the UI.
   /// @return True if a connection request is pending, false otherwise.
   bool isConnectRequested() const;
   /// @brief Thread-safely retrieves the currently configured CoAP endpoint (IP, port, and resource).
   /// @return Copy of the active EndpointConfig structure.
   EndpointConfig getEndpointConfig() const;
   /// @brief Atomically reads and resets any pending byte-offset seek request from the UI.
   /// @return Requested byte offset to skip in the input file, or 0 if no seek was requested.
   long consumeSeekBytesRequest();
   /// @brief Retrieves and clears a pending user-selected CSV file path if available.
   /// @param out_path Output string populated with the selected file path when available.
   /// @return True if a pending file selection was consumed, false otherwise.
   bool consumeSelectedFile(std::string &out_path);
   /// @brief Enters the main UI rendering loop until the window is closed or stopped.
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

      /// @brief Allocates fixed-capacity storage vectors for timestamps and 3-axis values.
      /// @param capacity Maximum number of elements the ring buffer can hold.
      explicit ScrollingRingBuffer(int capacity);
      /// @brief Appends a single sample, overwriting the oldest entry when full.
      /// @param timestamp Sample timestamp in seconds.
      /// @param ax X-axis acceleration value.
      /// @param ay Y-axis acceleration value.
      /// @param az Z-axis acceleration value.
      void addPoint(double timestamp, double ax, double ay, double az);
      /// @brief Resets the write offset and active sample count to zero.
      void clear();
   };

   struct DirEntry {
      std::string name;
      bool is_dir;
      uintmax_t size_bytes;
   };

   /// @brief Tears down ImPlot, Dear ImGui, and the GLFW window context.
   void shutdown();
   /// @brief Copies incoming samples from the shared ring buffer into contiguous render-thread vectors.
   void syncPlotBuffers();
   /// @brief Renders a single complete ImGui/ImPlot frame and swaps buffers.
   void renderFrame();
   /// @brief Renders the top toolbar for CoAP IP, port, resource path, and connection controls.
   void renderEndpointBar();
   /// @brief Renders the modal dialog for browsing directories and selecting dataset CSV files.
   void renderFileBrowserModal();
   /// @brief Renders connection status, sample counters, playback controls, and active annotations.
   void renderStatusBanner();
   /// @brief Scans the specified filesystem path and populates sorted directory entries.
   /// @param dir_path Filesystem directory path to list.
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
   std::string m_current_annotation;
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
