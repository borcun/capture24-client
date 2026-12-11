#include "coap_server.h"
#include <cstring>
#include <arpa/inet.h>

CoapServer::CoapServer(const std::string &resource_path)
{
  m_resource_path = resource_path;
  m_ctx = nullptr;
  m_resource = nullptr;
  m_callback = nullptr;
  m_user_ctx = nullptr;
  m_running = false;
  m_has_received_first = false;
}

CoapServer::CoapServer(const CoapServer &other) {
  // do nothing
}

CoapServer::~CoapServer() {
  stop();
  
  if (m_ctx != nullptr) {
    coap_free_context(m_ctx);
    m_ctx = nullptr;
  }
  
  coap_cleanup();
}

CoapServer &CoapServer::operator=(const CoapServer &other) {
  return *this;
}

void CoapServer::setSampleCallback(SampleCallback cb, void *user_ctx) {
  m_callback = cb;
  m_user_ctx = user_ctx;

  return;
}

bool CoapServer::bind(const std::string &listen_ip, uint16_t port) {
  coap_startup();

  coap_address_t addr;
  
  coap_address_init(&addr);
  addr.addr.sin.sin_family = AF_INET;
  addr.addr.sin.sin_port = htons(port);
  addr.size = sizeof(struct sockaddr_in);

  if (::inet_pton(AF_INET, listen_ip.c_str(), &addr.addr.sin.sin_addr) != 1) {
    return false;
  }

  m_ctx = coap_new_context(nullptr);
  
  if (m_ctx == nullptr) {
    return false;
  }

  coap_endpoint_t *endpoint = coap_new_endpoint(m_ctx, &addr, COAP_PROTO_UDP);
  
  if (endpoint == nullptr) {
    coap_free_context(m_ctx);
    m_ctx = nullptr;
    return false;
  }

  coap_str_const_t *uri = coap_make_str_const(m_resource_path.c_str());

  m_resource = coap_resource_init(uri, 0);

  if (m_resource == nullptr) {
    coap_free_context(m_ctx);
    m_ctx = nullptr;
    return false;
  }

  coap_resource_set_userdata(m_resource, this);
  coap_register_request_handler(m_resource, COAP_REQUEST_PUT, &CoapServer::onPutRequest);
  coap_add_resource(m_ctx, m_resource);

  m_has_received_first = false;
  
  return true;
}

bool CoapServer::pollOnce(uint32_t timeout_ms) {
  if (m_ctx == nullptr) {
    return false;
  }
  
  int result = coap_io_process(m_ctx, timeout_ms);

  return result >= 0;
}

void CoapServer::run() {
  if (m_ctx == nullptr) {
    return;
  }
  
  m_running = true;
  
  while (m_running) {
    // 10 ms bounded poll so stop() flags (e.g. SIGINT) are checked promptly
    if (coap_io_process(m_ctx, 10U) < 0) {
      break;
    }
  }

  return;
}

void CoapServer::stop() {
  m_running = false;
}

void CoapServer::onPutRequest(coap_resource_t *resource, coap_session_t * session,
                              const coap_pdu_t *request, const coap_string_t *query,
                              coap_pdu_t *response) {
  CoapServer *self = static_cast<CoapServer *>(coap_resource_get_userdata(resource));
  
  if (self != nullptr) {
    self->handlePut(request, response);
  }
  else {
    coap_pdu_set_code(response, COAP_RESPONSE_CODE_INTERNAL_ERROR);
  }

  return;
}

void CoapServer::handlePut(const coap_pdu_t *request, coap_pdu_t *response) {
  size_t len = 0;
  const uint8_t *data = nullptr;

  if (!coap_get_data(request, &len, &data) || data == nullptr || len != 36U) {
    coap_pdu_set_code(response, COAP_RESPONSE_CODE_BAD_REQUEST);
    return;
  }

  Point point;
  uint8_t flags = 0U;
  
  if (!decode(data, len, point, flags)) {
    coap_pdu_set_code(response, COAP_RESPONSE_CODE_BAD_REQUEST);
    return;
  }

  if (m_callback != nullptr) {
    m_callback(point, flags, m_user_ctx);
  }

  if (!m_has_received_first) {
    coap_pdu_set_code(response, COAP_RESPONSE_CODE_CREATED); // 2.01 Created
    m_has_received_first = true;
  }
  else {
    coap_pdu_set_code(response, COAP_RESPONSE_CODE_CHANGED); // 2.04 Changed
  }

  if (flags & FLAG_END_OF_STREAM) {
    m_has_received_first = false;
  }

  return;
}
