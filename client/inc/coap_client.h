#pragma once

#include <string>
#include <coap3/coap.h>
#include "spline_type.h"

class CoapClient {
public:
  CoapClient(const std::string &resource_path, bool confirmable);
  virtual ~CoapClient();

  bool connect(const std::string &server_ip, const uint16_t server_port);
  void disconnect();

  // Sends a single Point sample over CoAP
  bool send(const Point &sample, uint8_t flags);

private:
  std::string m_resource_path;
  coap_pdu_type_t m_type;
  coap_context_t *m_ctx;
  coap_session_t *m_session;

  CoapClient(const CoapClient &other);
  CoapClient &operator=(const CoapClient &other);
};
