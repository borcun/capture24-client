#pragma once

#include <string>
#include <coap3/coap.h>
#include "spline_type.h"

class CoapServer {
 public:
  typedef void (*SampleCallback)(const Point &point, uint8_t flags, void *user_ctx);

  CoapServer(const std::string &resource_path);
  virtual ~CoapServer();

  bool bind(const std::string &listen_ip, uint16_t port);
  void setSampleCallback(SampleCallback cb, void *user_ctx);

  // Polls socket once (timeout_ms: COAP_IO_NO_WAIT or bounded ms like 10)
  bool pollOnce(uint32_t timeout_ms);

  // Blocking event loop until stop() is called (e.g., from SIGINT handler)
  void run();
  void stop();

 private:
  std::string m_resource_path;
  coap_context_t *m_ctx;
  coap_resource_t *m_resource;
  SampleCallback m_callback;
  void *m_user_ctx;
  bool m_running;
  bool m_has_received_first;

  CoapServer(const CoapServer &other);
  CoapServer &operator=(const CoapServer &other);

  static void onPutRequest(coap_resource_t *resource,
                           coap_session_t *session,
                           const coap_pdu_t *request,
                           const coap_string_t *query,
                           coap_pdu_t *response);

  void handlePut(const coap_pdu_t *request, coap_pdu_t *response);

};
