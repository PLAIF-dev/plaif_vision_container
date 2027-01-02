// Diagnostic for the Jazzy 28.1.22 D8 test only. See concurrency-verification.md.
// Let other executor threads run after the goal response mutex is released.
// Delaying send_goal_response itself would keep that mutex locked.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <rcl_action/action_server.h>
#include <rcutils/logging.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static _Thread_local bool response_sent;

static void* next_symbol(const char* name) {
  void* symbol = dlsym(RTLD_NEXT, name);
  if (!symbol) {
    fprintf(stderr, "Cannot resolve %s\n", name);
    abort();
  }
  return symbol;
}

rcl_ret_t rcl_action_send_goal_response(const rcl_action_server_t* server,
                                        rmw_request_id_t*          header,
                                        void*                      response) {
  __typeof__(&rcl_action_send_goal_response) send = next_symbol("rcl_action_send_goal_response");
  rcl_ret_t                                  rc   = send(server, header, response);
  // D8 sends exactly one accepted goal followed by a rejected one.
  response_sent = rc == RCL_RET_OK && *(const unsigned char*)response != 0;
  return rc;
}

bool rcutils_logging_logger_is_enabled_for(const char* name,
                                           int         severity) {
  __typeof__(&rcutils_logging_logger_is_enabled_for) enabled = next_symbol("rcutils_logging_logger_is_enabled_for");
  if (response_sent) {
    response_sent = false;
    fprintf(stderr, "[D8] accepted response sent, yielding for 50 ms\n");
    usleep(50000);
  }
  return enabled(name, severity);
}

rcl_action_goal_handle_t* rcl_action_accept_new_goal(rcl_action_server_t*          server,
                                                     const rcl_action_goal_info_t* info) {
  __typeof__(&rcl_action_accept_new_goal) accept_goal = next_symbol("rcl_action_accept_new_goal");
  fprintf(stderr, "[D8] registering goal\n");
  response_sent = false;
  return accept_goal(server, info);
}

rcl_ret_t rcl_action_send_result_response(const rcl_action_server_t* server,
                                          rmw_request_id_t*          header,
                                          void*                      response) {
  __typeof__(&rcl_action_send_result_response) send = next_symbol("rcl_action_send_result_response");
  fprintf(stderr, "[D8] result status %d\n", *(const signed char*)response);
  return send(server, header, response);
}
