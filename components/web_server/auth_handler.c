/**
 * @author Jaya Satish
 *
 *@copyright Copyright (c) 2023
 *Licensed under MIT
 *
 */
#include <esp_log.h>
#include <esp_random.h>
#include <sys/param.h>
#include <stdio.h>
#include <string.h>
#include "request_handler.h"
#include "auth_handler.h"
#include "router_globals.h"
#include "ota_handler.h"
#include "esp_http_server.h"
#include "utils.h"

#define HTTPD_400 "400 Bad Request"
#define HTTPD_401 "401 Unauthorized"
#define HTTPD_403 "403 Forbidden"
#define SESSION_TOKEN_LEN 32

int max_login_attempts;
int lock_out_time_minutes;

int failed_attempts_count = 0;
float block_start_time = 0;

#define BLOCKING_TIME_SEC (lock_out_time_minutes * 60)

basic_auth_info_t auth_info = {};

static char session_token[SESSION_TOKEN_LEN + 1] = {0};
static bool session_active = false;

static bool block_request(void)
{
    float current_time = system_uptime_s();
    if ((block_start_time > 0) && ((block_start_time + BLOCKING_TIME_SEC) < current_time))
    {
        block_start_time = 0;
        failed_attempts_count = 0;
    }
    return (failed_attempts_count >= max_login_attempts && (block_start_time + BLOCKING_TIME_SEC) > current_time);
}

static void generate_session_token(void)
{
    uint8_t raw[16];
    esp_fill_random(raw, sizeof(raw));
    for (int i = 0; i < 16; i++)
    {
        snprintf(&session_token[i * 2], 3, "%02x", raw[i]);
    }
    session_token[SESSION_TOKEN_LEN] = '\0';
    session_active = true;
}

static bool ct_equal(const char *a, const char *b, size_t len)
{
    uint8_t diff = 0;
    for (size_t i = 0; i < len; i++)
    {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0;
}

static bool is_auth_disabled(void)
{
    return (auth_info.username != NULL && auth_info.username[0] == '\0' &&
            auth_info.password != NULL && auth_info.password[0] == '\0');
}

bool is_authenticated_request(httpd_req_t *req)
{
    if (is_auth_disabled())
    {
        return true;
    }

    if (!session_active || strlen(session_token) != SESSION_TOKEN_LEN)
    {
        return false;
    }

    size_t cookie_len = httpd_req_get_hdr_value_len(req, "Cookie");
    if (cookie_len == 0 || cookie_len > 511)
    {
        return false;
    }

    char cookie_buf[512];
    if (httpd_req_get_hdr_value_str(req, "Cookie", cookie_buf, cookie_len + 1) != ESP_OK)
    {
        return false;
    }

    const char *p = strstr(cookie_buf, "session=");
    if (p == NULL)
    {
        return false;
    }
    p += strlen("session=");
    if (strlen(p) < SESSION_TOKEN_LEN)
    {
        return false;
    }

    return ct_equal(p, session_token, SESSION_TOKEN_LEN);
}

static esp_err_t send_login_json(httpd_req_t *req, const char *status, const char *json)
{
    if (status != NULL)
    {
        httpd_resp_set_status(req, status);
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
}

esp_err_t login_post_handler(httpd_req_t *req)
{
    if (block_request())
    {
        int remaining = (int)((block_start_time + BLOCKING_TIME_SEC) - system_uptime_s());
        if (remaining < 1)
        {
            remaining = 1;
        }
        char msg[64];
        snprintf(msg, sizeof(msg), "{\"ok\":false,\"locked\":true,\"retryAfter\":%d}", remaining);
        return send_login_json(req, HTTPD_403, msg);
    }

    if (req->content_len <= 0 || req->content_len > 384)
    {
        return send_login_json(req, HTTPD_400, "{\"ok\":false}");
    }

    char body[385];
    int received = 0;
    while (received < req->content_len)
    {
        int ret = httpd_req_recv(req, body + received, req->content_len - received);
        if (ret <= 0)
        {
            if (ret == HTTPD_SOCK_ERR_TIMEOUT)
            {
                continue;
            }
            return send_login_json(req, HTTPD_400, "{\"ok\":false}");
        }
        received += ret;
    }
    body[received] = '\0';

    char raw_user[128] = {0};
    char raw_pass[128] = {0};
    httpd_query_key_value(body, "username", raw_user, sizeof(raw_user));
    httpd_query_key_value(body, "password", raw_pass, sizeof(raw_pass));

    char *user = url_decode(raw_user);
    char *pass = url_decode(raw_pass);
    bool valid = (user != NULL && pass != NULL &&
                  strcmp(user, auth_info.username) == 0 &&
                  strcmp(pass, auth_info.password) == 0);
    free(user);
    free(pass);

    if (valid)
    {
        failed_attempts_count = 0;
        block_start_time = 0;
        generate_session_token();
        static char set_cookie_hdr[96];
        snprintf(set_cookie_hdr, sizeof(set_cookie_hdr),
                 "session=%s; Path=/; HttpOnly; SameSite=Lax", session_token);
        httpd_resp_set_hdr(req, "Set-Cookie", set_cookie_hdr);
        return send_login_json(req, HTTPD_200, "{\"ok\":true}");
    }

    failed_attempts_count++;
    if (failed_attempts_count >= max_login_attempts && block_start_time == 0)
    {
        block_start_time = system_uptime_s();
    }
    int left = max_login_attempts - failed_attempts_count;
    if (left < 0)
    {
        left = 0;
    }
    char msg[64];
    snprintf(msg, sizeof(msg), "{\"ok\":false,\"attemptsLeft\":%d}", left);
    return send_login_json(req, HTTPD_401, msg);
}

esp_err_t logout_handler(httpd_req_t *req)
{
    session_active = false;
    memset(session_token, 0, sizeof(session_token));
    httpd_resp_set_hdr(req, "Set-Cookie", "session=; Path=/; Max-Age=0; HttpOnly; SameSite=Lax");
    httpd_resp_set_status(req, "302 Temporary Redirect");
    httpd_resp_set_hdr(req, "Location", "/login");
    return httpd_resp_send(req, "Logged out", HTTPD_RESP_USE_STRLEN);
}

esp_err_t authentication_handler(httpd_req_t *req, int req_id)
{
    if (is_authenticated_request(req))
    {
        httpd_resp_set_status(req, HTTPD_200);
        switch (req_id)
        {
        case POST_OTA_UPDATE_ID:
            return ota_update_handler(req);
        case COMMON_JS_ID:
            return common_js_response(req);
        case COMMON_DATA_ID:
            return common_data_request(req);
        default:
            return common_page_response_handler(req, req_id);
        }
    }

    if (req_id == SCAN_PAGE_ID || req_id == SETTINGS_PAGE_ID || req_id == INFO_PAGE_ID)
    {
        httpd_resp_set_status(req, "302 Temporary Redirect");
        httpd_resp_set_hdr(req, "Location", "/login");
        return httpd_resp_send(req, "Redirect to login", HTTPD_RESP_USE_STRLEN);
    }

    httpd_resp_set_status(req, block_request() ? HTTPD_403 : HTTPD_401);
    httpd_resp_set_hdr(req, "Connection", "close");
    return httpd_resp_send(req, NULL, 0);
}
