#include "tesla_proto.h"
#include "tesla_vin.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static bool contains(const uint8_t *hay, size_t hay_len, const uint8_t *needle, size_t needle_len)
{
    if (needle_len == 0 || hay_len < needle_len) return false;
    for (size_t i = 0; i + needle_len <= hay_len; i++) {
        if (memcmp(hay + i, needle, needle_len) == 0) return true;
    }
    return false;
}

static void expect_hex(const tesla_buf_t *buf, const char *hex)
{
    size_t n = strlen(hex) / 2;
    assert(buf->len == n);
    for (size_t i = 0; i < n; i++) {
        unsigned value = 0;
        assert(sscanf(hex + i * 2, "%02x", &value) == 1);
        assert(buf->data[i] == (uint8_t)value);
    }
}

int main(void)
{
    tesla_buf_t buf;
    tesla_meta_t meta;
    tesla_session_info_t info;
    tesla_routable_view_t view;
    uint8_t pubkey[TESLA_PUBKEY_LEN];
    uint8_t routing[16];
    uint8_t uuid[16];
    uint8_t prefix[8] = {0x1a, 0x87, 0xa5, 0xa7, 0x5f, 0x3d, 0xf8, 0x58};
    char name[19];
    const uint8_t *msg = NULL;
    size_t msg_len = 0;
    size_t consumed = 0;
    uint32_t result = 99;
    static const uint8_t session_info[] = {
        0x08, 0x06, 0x12, 0x41, 0x04, 0xc7, 0xa1, 0xf4, 0x71, 0x38, 0x48, 0x6a,
        0xa4, 0x72, 0x99, 0x71, 0x49, 0x48, 0x78, 0xd3, 0x3b, 0x1a, 0x24, 0xe3,
        0x95, 0x71, 0xf7, 0x48, 0xa6, 0xe1, 0x6c, 0x59, 0x55, 0xb3, 0xd8, 0x77,
        0xd3, 0xa6, 0xaa, 0xa0, 0xe9, 0x55, 0x16, 0x64, 0x74, 0xaf, 0x5d, 0x32,
        0xc4, 0x10, 0xf4, 0x39, 0xa2, 0x23, 0x41, 0x37, 0xad, 0x1b, 0xb0, 0x85,
        0xfd, 0x4e, 0x88, 0x13, 0xc9, 0x58, 0xf1, 0x1d, 0x97, 0x1a, 0x10, 0x4c,
        0x46, 0x3f, 0x9c, 0xc0, 0xd3, 0xd2, 0x69, 0x06, 0xe9, 0x82, 0xed, 0x22,
        0x4a, 0xdd, 0xe6, 0x25, 0x5a, 0x0a, 0x00, 0x00,
    };
    static const char *hmac_meta =
        "000106021135594a333031323334353637383941424306101588d5a30eabc6f8fc9a951b11f6fd11ff";
    static const char *gcm_meta =
        "000105010103021135594a333031323334353637383941424303104c463f9cc0d3d26906e982ed224adde6040400000a5f050400000007070400000002ff";
    static const uint8_t challenge[16] = {
        0x15, 0x88, 0xd5, 0xa3, 0x0e, 0xab, 0xc6, 0xf8,
        0xfc, 0x9a, 0x95, 0x1b, 0x11, 0xf6, 0xfd, 0x11,
    };
    static const uint8_t epoch[16] = {
        0x4c, 0x46, 0x3f, 0x9c, 0xc0, 0xd3, 0xd2, 0x69,
        0x06, 0xe9, 0x82, 0xed, 0x22, 0x4a, 0xdd, 0xe6,
    };
    static const uint8_t status[] = {0x0a, 0x02, 0x08, 0x00};

    assert(tesla_vin_ok("5YJ3E1EA7KF000000"));
    assert(!tesla_vin_ok("5YJ3E1EA7KF00000I"));
    assert(!tesla_vin_ok("5YJ3E1EA7KF00000O"));
    assert(!tesla_vin_ok("5YJ3E1EA7KF00000Q"));
    char short_vin[TESLA_VIN_LEN];
    memset(short_vin, '1', sizeof(short_vin));
    short_vin[5] = '\0';
    assert(!tesla_vin_ok(short_vin));
    assert(tesla_vin_cycle('0', -1) == 'Z');
    assert(tesla_vin_cycle('Z', 1) == '0');
    assert(tesla_vin_cycle('1', 1) == '2');
    assert(tesla_vin_cycle('H', 1) == 'J');
    tesla_local_name(prefix, name);
    assert(strcmp(name, "S1a87a5a75f3df858C") == 0);

    assert(tesla_build_info_whitelist(&buf));
    expect_hex(&buf, "0a020805");
    assert(tesla_build_rke(&buf, TESLA_RKE_UNLOCK));
    expect_hex(&buf, "1000");
    assert(tesla_build_rke(&buf, TESLA_RKE_LOCK));
    expect_hex(&buf, "1001");
    assert(tesla_build_rke(&buf, TESLA_RKE_WAKE));
    expect_hex(&buf, "101e");
    assert(tesla_build_open_trunk(&buf));
    expect_hex(&buf, "22022803");
    assert(tesla_build_open_charge_port(&buf));
    expect_hex(&buf, "1203f20300");
    assert(tesla_build_charge_state_query(&buf));
    expect_hex(&buf, "12040a021200");

    memset(&meta, 0, sizeof(meta));
    meta.signature_type = TESLA_SIG_HMAC;
    meta.vin = "5YJ30123456789ABC";
    meta.challenge = challenge;
    meta.challenge_len = sizeof(challenge);
    assert(tesla_metadata_write(&buf, &meta));
    expect_hex(&buf, hmac_meta);

    memset(&meta, 0, sizeof(meta));
    meta.signature_type = TESLA_SIG_AES_GCM_PERSONALIZED;
    meta.has_domain = true;
    meta.domain = TESLA_DOMAIN_INFOTAINMENT;
    meta.vin = "5YJ30123456789ABC";
    meta.epoch = epoch;
    meta.has_expires = true;
    meta.expires_at = 2655;
    meta.has_counter = true;
    meta.counter = 7;
    meta.has_flags = true;
    meta.flags = TESLA_FLAG_ENCRYPT_RESPONSE;
    assert(tesla_metadata_write(&buf, &meta));
    expect_hex(&buf, gcm_meta);

    memset(pubkey, 0x11, sizeof(pubkey));
    pubkey[0] = 0x04;
    memset(routing, 0x22, sizeof(routing));
    memset(uuid, 0x33, sizeof(uuid));
    assert(tesla_build_add_key_request(&buf, pubkey, TESLA_ROLE_OWNER, TESLA_FORM_CLOUD_KEY));
    assert(buf.len > TESLA_PUBKEY_LEN);
    assert(contains(buf.data, buf.len, pubkey, TESLA_PUBKEY_LEN));
    assert(buf.data[buf.len - 2] == 0x18);
    assert(buf.data[buf.len - 1] == TESLA_SIG_PRESENT_KEY);
    uint8_t bad_pub[TESLA_PUBKEY_LEN];
    memset(bad_pub, 0x22, sizeof(bad_pub));
    assert(!tesla_build_add_key_request(&buf, bad_pub, TESLA_ROLE_OWNER, TESLA_FORM_CLOUD_KEY));

    assert(tesla_build_session_request(&buf, TESLA_DOMAIN_VEHICLE_SECURITY, routing, pubkey, uuid));
    assert(tesla_parse_routable(buf.data, buf.len, &view));
    assert(!view.has_payload);
    assert(!view.has_session_info);

    assert(tesla_frame(&buf, (const uint8_t *)"abc", 3));
    expect_hex(&buf, "0003616263");
    assert(tesla_frame_take(buf.data, buf.len, &consumed, &msg, &msg_len));
    assert(consumed == 5);
    assert(msg_len == 3);
    assert(memcmp(msg, "abc", 3) == 0);
    assert(!tesla_frame_take(buf.data, 3, &consumed, &msg, &msg_len));

    assert(tesla_parse_session_info(session_info, sizeof(session_info), &info));
    assert(info.counter == 6);
    assert(info.public_key[0] == 0x04);
    assert(info.public_key[1] == 0xc7);
    assert(info.epoch[0] == 0x4c);
    assert(info.epoch[15] == 0xe6);
    assert(info.has_clock);
    assert(info.clock_time == 2650);

    assert(tesla_car_result(status, sizeof(status), &result));
    assert(result == 0);
    return 0;
}
