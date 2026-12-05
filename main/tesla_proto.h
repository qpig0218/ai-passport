#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Builders for the Tesla vehicle-command BLE payloads.
 *
 * Field numbers follow teslamotors/vehicle-command protobuf sources
 * (vcsec.proto, universal_message.proto, signatures.proto, keys.proto,
 * car_server.proto) as of the main branch read for this port.
 *
 * Authenticated commands still need a live session with a car. Builders here
 * only assemble bytes; they do not claim a vehicle accepted them.
 * NEEDS REAL CAR TESTING.
 */

#define TESLA_PROTO_MAX 768
#define TESLA_PUBKEY_LEN 65

#define TESLA_DOMAIN_VEHICLE_SECURITY 2
#define TESLA_DOMAIN_INFOTAINMENT 3

#define TESLA_ROLE_OWNER 2
#define TESLA_ROLE_DRIVER 3
#define TESLA_FORM_CLOUD_KEY 9

#define TESLA_RKE_UNLOCK 0
#define TESLA_RKE_LOCK 1
#define TESLA_RKE_WAKE 30
#define TESLA_CLOSURE_OPEN 3

#define TESLA_SIG_PRESENT_KEY 2
#define TESLA_SIG_AES_GCM_PERSONALIZED 5
#define TESLA_SIG_HMAC 6

#define TESLA_FLAG_ENCRYPT_RESPONSE 2u

typedef struct {
    uint8_t data[TESLA_PROTO_MAX];
    size_t len;
} tesla_buf_t;

void tesla_buf_init(tesla_buf_t *buf);

bool tesla_build_info_whitelist(tesla_buf_t *out);
bool tesla_build_rke(tesla_buf_t *out, uint32_t action);
bool tesla_build_open_trunk(tesla_buf_t *out);
bool tesla_build_open_charge_port(tesla_buf_t *out);
bool tesla_build_charge_state_query(tesla_buf_t *out);
bool tesla_build_add_key_request(tesla_buf_t *out, const uint8_t pubkey[TESLA_PUBKEY_LEN],
                                 uint32_t role, uint32_t form_factor);

typedef struct {
    uint8_t signature_type;
    bool has_domain;
    uint8_t domain;
    const char *vin;
    const uint8_t *epoch;
    bool has_expires;
    uint32_t expires_at;
    bool has_counter;
    uint32_t counter;
    const uint8_t *challenge;
    size_t challenge_len;
    bool has_flags;
    uint32_t flags;
} tesla_meta_t;

bool tesla_metadata_write(tesla_buf_t *out, const tesla_meta_t *meta);

bool tesla_build_session_request(tesla_buf_t *out, uint8_t domain,
                                 const uint8_t routing[16],
                                 const uint8_t pubkey[TESLA_PUBKEY_LEN],
                                 const uint8_t uuid[16]);

bool tesla_build_gcm_command(tesla_buf_t *out, uint8_t domain,
                             const uint8_t routing[16],
                             const uint8_t pubkey[TESLA_PUBKEY_LEN],
                             const uint8_t epoch[16],
                             const uint8_t nonce[12],
                             uint32_t counter, uint32_t expires_at,
                             const uint8_t tag[16],
                             const uint8_t *ciphertext, size_t ciphertext_len,
                             const uint8_t uuid[16], uint32_t flags);

bool tesla_frame(tesla_buf_t *out, const uint8_t *msg, size_t len);
bool tesla_frame_take(const uint8_t *framed, size_t framed_len, size_t *consumed,
                      const uint8_t **msg, size_t *msg_len);

typedef struct {
    uint32_t counter;
    uint8_t public_key[TESLA_PUBKEY_LEN];
    size_t public_key_len;
    uint8_t epoch[16];
    size_t epoch_len;
    uint32_t clock_time;
    bool has_clock;
} tesla_session_info_t;

bool tesla_parse_session_info(const uint8_t *bytes, size_t len, tesla_session_info_t *info);

typedef struct {
    bool has_payload;
    const uint8_t *payload;
    size_t payload_len;
    bool has_session_info;
    const uint8_t *session_info;
    size_t session_info_len;
    bool has_fault;
    uint32_t fault;
    bool has_operation;
    uint32_t operation;
} tesla_routable_view_t;

bool tesla_parse_routable(const uint8_t *bytes, size_t len, tesla_routable_view_t *view);

/* Car-server Response.actionStatus.result, when the decrypted payload is a
 * Response whose first field is ActionStatus. Returns false if absent. */
bool tesla_car_result(const uint8_t *payload, size_t len, uint32_t *result);
