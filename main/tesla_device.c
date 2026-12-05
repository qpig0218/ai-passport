#include "tesla_device.h"

#include "demo_radio.h"
#include "tesla_proto.h"
#include "tesla_vin.h"

#include "esp_log.h"
#include "nvs.h"
#include "psa/crypto.h"

#include <string.h>

static const char *TAG = "tesla";
static bool s_ready;
static psa_key_id_t s_key;
static uint8_t s_pub[65];

static esp_err_t import_saved(const uint8_t *blob, size_t len)
{
    psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attr, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attr, 256);
    psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_EXPORT | PSA_KEY_USAGE_DERIVE | PSA_KEY_USAGE_SIGN_HASH);
    psa_set_key_algorithm(&attr, PSA_ALG_ECDH);
    if (psa_import_key(&attr, blob, len, &s_key) != PSA_SUCCESS) return ESP_FAIL;
    size_t pub_len = 0;
    if (psa_export_public_key(s_key, s_pub, sizeof(s_pub), &pub_len) != PSA_SUCCESS || pub_len != 65) {
        return ESP_FAIL;
    }
    s_ready = true;
    return ESP_OK;
}

esp_err_t tesla_ensure_key(uint8_t pubkey[65])
{
    if (s_ready) {
        memcpy(pubkey, s_pub, 65);
        return ESP_OK;
    }
    if (psa_crypto_init() != PSA_SUCCESS) return ESP_FAIL;
    esp_err_t err = demo_radio_nvs_prepare();
    if (err != ESP_OK) return err;
    nvs_handle_t handle;
    uint8_t blob[160];
    size_t len = sizeof(blob);
    if (nvs_open("tesla", NVS_READONLY, &handle) == ESP_OK) {
        esp_err_t read = nvs_get_blob(handle, "priv", blob, &len);
        nvs_close(handle);
        if (read == ESP_OK && import_saved(blob, len) == ESP_OK) {
            memcpy(pubkey, s_pub, 65);
            return ESP_OK;
        }
    }
    psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attr, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attr, 256);
    psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_EXPORT | PSA_KEY_USAGE_DERIVE | PSA_KEY_USAGE_SIGN_HASH);
    psa_set_key_algorithm(&attr, PSA_ALG_ECDH);
    if (psa_generate_key(&attr, &s_key) != PSA_SUCCESS) return ESP_FAIL;
    size_t pub_len = 0;
    size_t priv_len = 0;
    if (psa_export_public_key(s_key, s_pub, sizeof(s_pub), &pub_len) != PSA_SUCCESS || pub_len != 65) {
        return ESP_FAIL;
    }
    if (psa_export_key(s_key, blob, sizeof(blob), &priv_len) != PSA_SUCCESS) return ESP_FAIL;
    if (nvs_open("tesla", NVS_READWRITE, &handle) == ESP_OK) {
        nvs_set_blob(handle, "priv", blob, priv_len);
        nvs_commit(handle);
        nvs_close(handle);
    }
    s_ready = true;
    memcpy(pubkey, s_pub, 65);
    ESP_LOGI(TAG, "generated P-256 key");
    return ESP_OK;
}

bool tesla_has_key(void) { return s_ready; }

void tesla_pubkey_hex(const uint8_t pubkey[65], char out[9])
{
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 4; i++) {
        out[i * 2] = hex[pubkey[1 + i] >> 4];
        out[i * 2 + 1] = hex[pubkey[1 + i] & 0x0F];
    }
    out[8] = '\0';
}

esp_err_t tesla_local_name_vin(const char vin[18], char out[19])
{
    if (!tesla_vin_ok(vin)) return ESP_ERR_INVALID_ARG;
    uint8_t hash[20];
    size_t hash_len = 0;
    if (psa_crypto_init() != PSA_SUCCESS) return ESP_FAIL;
    if (psa_hash_compute(PSA_ALG_SHA_1, (const uint8_t *)vin, TESLA_VIN_LEN, hash, sizeof(hash), &hash_len) != PSA_SUCCESS) {
        return ESP_FAIL;
    }
    tesla_local_name(hash, out);
    return ESP_OK;
}

esp_err_t tesla_build_ui_command(int cmd, const passport_cfg_t *cfg, const uint8_t pubkey[65],
                                 uint8_t *out, size_t cap, size_t *out_len)
{
    tesla_buf_t msg;
    tesla_buf_t framed;
    bool ok = false;
    (void)cfg;
    if (cmd == 0) ok = tesla_build_add_key_request(&msg, pubkey, TESLA_ROLE_OWNER, TESLA_FORM_CLOUD_KEY);
    else if (cmd == 1) ok = tesla_build_rke(&msg, TESLA_RKE_UNLOCK);
    else if (cmd == 2) ok = tesla_build_rke(&msg, TESLA_RKE_LOCK);
    else if (cmd == 3) ok = tesla_build_rke(&msg, TESLA_RKE_WAKE);
    else if (cmd == 4) ok = tesla_build_open_trunk(&msg);
    else if (cmd == 5) ok = tesla_build_open_charge_port(&msg);
    else if (cmd == 6) ok = tesla_build_charge_state_query(&msg);
    if (!ok || !tesla_frame(&framed, msg.data, msg.len)) return ESP_FAIL;
    if (framed.len > cap) return ESP_ERR_NO_MEM;
    memcpy(out, framed.data, framed.len);
    *out_len = framed.len;
    /* NEEDS REAL CAR: the whitelist add-key frame is the present-key envelope.
     * Lock/unlock/trunk/charge still need the encrypted session from protocol.md
     * before a vehicle will accept them. */
    ESP_LOGW(TAG, "built %u byte Tesla frame for cmd %d; radio session needs a real car",
             (unsigned)framed.len, cmd);
    return ESP_OK;
}
