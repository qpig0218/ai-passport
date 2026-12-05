#include "tesla_proto.h"

#include <string.h>

void tesla_buf_init(tesla_buf_t *buf)
{
    buf->len = 0;
}

static bool push(tesla_buf_t *buf, uint8_t byte)
{
    if (buf->len >= TESLA_PROTO_MAX) return false;
    buf->data[buf->len++] = byte;
    return true;
}

static bool push_bytes(tesla_buf_t *buf, const uint8_t *data, size_t len)
{
    if (buf->len + len > TESLA_PROTO_MAX) return false;
    if (len != 0) memcpy(buf->data + buf->len, data, len);
    buf->len += len;
    return true;
}

static bool write_varint(tesla_buf_t *buf, uint64_t value)
{
    do {
        uint8_t byte = (uint8_t)(value & 0x7Fu);
        value >>= 7;
        if (value != 0) byte |= 0x80u;
        if (!push(buf, byte)) return false;
    } while (value != 0);
    return true;
}

static bool write_key(tesla_buf_t *buf, uint32_t field, uint32_t wire)
{
    return write_varint(buf, ((uint64_t)field << 3) | wire);
}

static bool pb_varint(tesla_buf_t *buf, uint32_t field, uint32_t value)
{
    return write_key(buf, field, 0) && write_varint(buf, value);
}

static bool pb_fixed32(tesla_buf_t *buf, uint32_t field, uint32_t value)
{
    if (!write_key(buf, field, 5)) return false;
    for (int i = 0; i < 4; i++) {
        if (!push(buf, (uint8_t)((value >> (8 * i)) & 0xFF))) return false;
    }
    return true;
}

static bool pb_bytes(tesla_buf_t *buf, uint32_t field, const uint8_t *data, size_t len)
{
    return write_key(buf, field, 2) && write_varint(buf, len) && push_bytes(buf, data, len);
}

static bool pb_sub(tesla_buf_t *buf, uint32_t field, const tesla_buf_t *inner)
{
    return pb_bytes(buf, field, inner->data, inner->len);
}

bool tesla_build_info_whitelist(tesla_buf_t *out)
{
    tesla_buf_t req;
    tesla_buf_init(&req);
    tesla_buf_init(out);
    /* InformationRequest.informationRequestType = GET_WHITELIST_INFO (5). */
    if (!pb_varint(&req, 1, 5)) return false;
    return pb_sub(out, 1, &req);
}

bool tesla_build_rke(tesla_buf_t *out, uint32_t action)
{
    tesla_buf_init(out);
    /* Oneof presence: encode even when the action is the zero value UNLOCK. */
    return pb_varint(out, 2, action);
}

bool tesla_build_open_trunk(tesla_buf_t *out)
{
    tesla_buf_t move;
    tesla_buf_init(&move);
    tesla_buf_init(out);
    /* ClosureMoveRequest.rearTrunk = OPEN. */
    if (!pb_varint(&move, 5, TESLA_CLOSURE_OPEN)) return false;
    return pb_sub(out, 4, &move);
}

bool tesla_build_open_charge_port(tesla_buf_t *out)
{
    tesla_buf_t door;
    tesla_buf_t vehicle;
    tesla_buf_init(&door);
    tesla_buf_init(&vehicle);
    tesla_buf_init(out);
    /* VehicleAction.chargePortDoorOpen is an empty message at field 62. */
    if (!pb_sub(&vehicle, 62, &door)) return false;
    return pb_sub(out, 2, &vehicle);
}

bool tesla_build_charge_state_query(tesla_buf_t *out)
{
    tesla_buf_t charge;
    tesla_buf_t data;
    tesla_buf_t vehicle;
    tesla_buf_init(&charge);
    tesla_buf_init(&data);
    tesla_buf_init(&vehicle);
    tesla_buf_init(out);
    if (!pb_sub(&data, 2, &charge)) return false;
    if (!pb_sub(&vehicle, 1, &data)) return false;
    return pb_sub(out, 2, &vehicle);
}

bool tesla_build_add_key_request(tesla_buf_t *out, const uint8_t pubkey[TESLA_PUBKEY_LEN],
                                 uint32_t role, uint32_t form_factor)
{
    tesla_buf_t key;
    tesla_buf_t change;
    tesla_buf_t meta;
    tesla_buf_t op;
    tesla_buf_t unsigned_msg;
    tesla_buf_t signed_msg;
    tesla_buf_init(&key);
    tesla_buf_init(&change);
    tesla_buf_init(&meta);
    tesla_buf_init(&op);
    tesla_buf_init(&unsigned_msg);
    tesla_buf_init(&signed_msg);
    tesla_buf_init(out);
    if (pubkey == NULL || pubkey[0] != 0x04) return false;

    if (!pb_bytes(&key, 1, pubkey, TESLA_PUBKEY_LEN)) return false;
    if (!pb_sub(&change, 1, &key)) return false;
    if (!pb_varint(&change, 4, role)) return false;
    if (!pb_sub(&op, 5, &change)) return false;
    if (!pb_varint(&meta, 1, form_factor)) return false;
    if (!pb_sub(&op, 6, &meta)) return false;
    if (!pb_sub(&unsigned_msg, 16, &op)) return false;
    if (!pb_bytes(&signed_msg, 2, unsigned_msg.data, unsigned_msg.len)) return false;
    if (!pb_varint(&signed_msg, 3, TESLA_SIG_PRESENT_KEY)) return false;
    return pb_sub(out, 1, &signed_msg);
}

static bool tlv(tesla_buf_t *out, uint8_t tag, const uint8_t *value, size_t len)
{
    if (len > 255) return false;
    if (!push(out, tag) || !push(out, (uint8_t)len)) return false;
    return push_bytes(out, value, len);
}

static bool tlv_u32(tesla_buf_t *out, uint8_t tag, uint32_t value)
{
    uint8_t be[4] = {
        (uint8_t)(value >> 24),
        (uint8_t)(value >> 16),
        (uint8_t)(value >> 8),
        (uint8_t)value,
    };
    return tlv(out, tag, be, sizeof(be));
}

bool tesla_metadata_write(tesla_buf_t *out, const tesla_meta_t *meta)
{
    uint8_t sig = meta->signature_type;
    tesla_buf_init(out);
    /* Tags are written in ascending numeric order, then terminated with 0xFF. */
    if (!tlv(out, 0, &sig, 1)) return false;
    if (meta->has_domain) {
        if (!tlv(out, 1, &meta->domain, 1)) return false;
    }
    if (meta->vin != NULL) {
        if (strlen(meta->vin) != 17) return false;
        if (!tlv(out, 2, (const uint8_t *)meta->vin, 17)) return false;
    }
    if (meta->epoch != NULL) {
        if (!tlv(out, 3, meta->epoch, 16)) return false;
    }
    if (meta->has_expires) {
        if (!tlv_u32(out, 4, meta->expires_at)) return false;
    }
    if (meta->has_counter) {
        if (!tlv_u32(out, 5, meta->counter)) return false;
    }
    if (meta->challenge != NULL) {
        if (!tlv(out, 6, meta->challenge, meta->challenge_len)) return false;
    }
    if (meta->has_flags) {
        if (!tlv_u32(out, 7, meta->flags)) return false;
    }
    return push(out, 0xFF);
}

bool tesla_build_session_request(tesla_buf_t *out, uint8_t domain,
                                 const uint8_t routing[16],
                                 const uint8_t pubkey[TESLA_PUBKEY_LEN],
                                 const uint8_t uuid[16])
{
    tesla_buf_t dest;
    tesla_buf_t from;
    tesla_buf_t request;
    tesla_buf_init(&dest);
    tesla_buf_init(&from);
    tesla_buf_init(&request);
    tesla_buf_init(out);
    if (pubkey == NULL || pubkey[0] != 0x04) return false;
    if (!pb_varint(&dest, 1, domain)) return false;
    if (!pb_sub(out, 6, &dest)) return false;
    if (!pb_bytes(&from, 2, routing, 16)) return false;
    if (!pb_sub(out, 7, &from)) return false;
    if (!pb_bytes(&request, 1, pubkey, TESLA_PUBKEY_LEN)) return false;
    if (!pb_sub(out, 14, &request)) return false;
    return pb_bytes(out, 51, uuid, 16);
}

bool tesla_build_gcm_command(tesla_buf_t *out, uint8_t domain,
                             const uint8_t routing[16],
                             const uint8_t pubkey[TESLA_PUBKEY_LEN],
                             const uint8_t epoch[16],
                             const uint8_t nonce[12],
                             uint32_t counter, uint32_t expires_at,
                             const uint8_t tag[16],
                             const uint8_t *ciphertext, size_t ciphertext_len,
                             const uint8_t uuid[16], uint32_t flags)
{
    tesla_buf_t dest;
    tesla_buf_t from;
    tesla_buf_t gcm;
    tesla_buf_t identity;
    tesla_buf_t sig;
    tesla_buf_init(&dest);
    tesla_buf_init(&from);
    tesla_buf_init(&gcm);
    tesla_buf_init(&identity);
    tesla_buf_init(&sig);
    tesla_buf_init(out);
    if (pubkey == NULL || pubkey[0] != 0x04 || ciphertext == NULL) return false;

    if (!pb_varint(&dest, 1, domain)) return false;
    if (!pb_sub(out, 6, &dest)) return false;
    if (!pb_bytes(&from, 2, routing, 16)) return false;
    if (!pb_sub(out, 7, &from)) return false;
    if (!pb_bytes(out, 10, ciphertext, ciphertext_len)) return false;

    if (!pb_bytes(&identity, 1, pubkey, TESLA_PUBKEY_LEN)) return false;
    if (!pb_sub(&sig, 1, &identity)) return false;
    if (!pb_bytes(&gcm, 1, epoch, 16)) return false;
    if (!pb_bytes(&gcm, 2, nonce, 12)) return false;
    if (!pb_varint(&gcm, 3, counter)) return false;
    if (!pb_fixed32(&gcm, 4, expires_at)) return false;
    if (!pb_bytes(&gcm, 5, tag, 16)) return false;
    /* SignatureData.AES_GCM_Personalized_data is field 5. */
    if (!pb_sub(&sig, 5, &gcm)) return false;
    if (!pb_sub(out, 13, &sig)) return false;
    if (!pb_bytes(out, 51, uuid, 16)) return false;
    return pb_varint(out, 52, flags);
}

bool tesla_frame(tesla_buf_t *out, const uint8_t *msg, size_t len)
{
    tesla_buf_init(out);
    if (len > 1024) return false;
    if (!push(out, (uint8_t)((len >> 8) & 0xFF))) return false;
    if (!push(out, (uint8_t)(len & 0xFF))) return false;
    return push_bytes(out, msg, len);
}

bool tesla_frame_take(const uint8_t *framed, size_t framed_len, size_t *consumed,
                      const uint8_t **msg, size_t *msg_len)
{
    size_t len;
    if (framed == NULL || framed_len < 2) return false;
    len = ((size_t)framed[0] << 8) | framed[1];
    if (len > 1024 || framed_len < 2 + len) return false;
    *msg = framed + 2;
    *msg_len = len;
    if (consumed) *consumed = 2 + len;
    return true;
}

static bool read_varint(const uint8_t *bytes, size_t len, size_t *index, uint64_t *value)
{
    uint64_t acc = 0;
    int shift = 0;
    while (*index < len && shift <= 28) {
        uint8_t byte = bytes[(*index)++];
        acc |= (uint64_t)(byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) {
            *value = acc;
            return true;
        }
        shift += 7;
    }
    return false;
}

static bool skip_wire(const uint8_t *bytes, size_t len, size_t *index, uint32_t wire)
{
    uint64_t n = 0;
    if (wire == 0) return read_varint(bytes, len, index, &n);
    if (wire == 5) {
        if (*index + 4 > len) return false;
        *index += 4;
        return true;
    }
    if (wire == 1) {
        if (*index + 8 > len) return false;
        *index += 8;
        return true;
    }
    if (wire == 2) {
        if (!read_varint(bytes, len, index, &n)) return false;
        if (*index + n > len) return false;
        *index += (size_t)n;
        return true;
    }
    return false;
}

bool tesla_parse_session_info(const uint8_t *bytes, size_t len, tesla_session_info_t *info)
{
    size_t index = 0;
    memset(info, 0, sizeof(*info));
    while (index < len) {
        uint64_t key = 0;
        uint32_t field;
        uint32_t wire;
        if (!read_varint(bytes, len, &index, &key)) return false;
        field = (uint32_t)(key >> 3);
        wire = (uint32_t)(key & 7u);
        if (field == 1 && wire == 0) {
            uint64_t counter = 0;
            if (!read_varint(bytes, len, &index, &counter) || counter > UINT32_MAX) return false;
            info->counter = (uint32_t)counter;
        } else if (field == 2 && wire == 2) {
            uint64_t n = 0;
            if (!read_varint(bytes, len, &index, &n)) return false;
            if (n > TESLA_PUBKEY_LEN || index + n > len) return false;
            memcpy(info->public_key, bytes + index, (size_t)n);
            info->public_key_len = (size_t)n;
            index += (size_t)n;
        } else if (field == 3 && wire == 2) {
            uint64_t n = 0;
            if (!read_varint(bytes, len, &index, &n)) return false;
            if (n > sizeof(info->epoch) || index + n > len) return false;
            memcpy(info->epoch, bytes + index, (size_t)n);
            info->epoch_len = (size_t)n;
            index += (size_t)n;
        } else if (field == 4 && wire == 5) {
            if (index + 4 > len) return false;
            info->clock_time = (uint32_t)bytes[index]
                | ((uint32_t)bytes[index + 1] << 8)
                | ((uint32_t)bytes[index + 2] << 16)
                | ((uint32_t)bytes[index + 3] << 24);
            info->has_clock = true;
            index += 4;
        } else if (!skip_wire(bytes, len, &index, wire)) {
            return false;
        }
    }
    return info->public_key_len == TESLA_PUBKEY_LEN && info->epoch_len == 16;
}

bool tesla_parse_routable(const uint8_t *bytes, size_t len, tesla_routable_view_t *view)
{
    size_t index = 0;
    memset(view, 0, sizeof(*view));
    while (index < len) {
        uint64_t key = 0;
        uint32_t field;
        uint32_t wire;
        if (!read_varint(bytes, len, &index, &key)) return false;
        field = (uint32_t)(key >> 3);
        wire = (uint32_t)(key & 7u);
        if ((field == 10 || field == 15) && wire == 2) {
            uint64_t n = 0;
            if (!read_varint(bytes, len, &index, &n) || index + n > len) return false;
            if (field == 10) {
                view->has_payload = true;
                view->payload = bytes + index;
                view->payload_len = (size_t)n;
            } else {
                view->has_session_info = true;
                view->session_info = bytes + index;
                view->session_info_len = (size_t)n;
            }
            index += (size_t)n;
        } else if (field == 12 && wire == 2) {
            uint64_t n = 0;
            size_t end;
            size_t inner;
            if (!read_varint(bytes, len, &index, &n) || index + n > len) return false;
            end = index + (size_t)n;
            inner = index;
            while (inner < end) {
                uint64_t ikey = 0;
                uint32_t ifield;
                uint32_t iwire;
                if (!read_varint(bytes, len, &inner, &ikey)) return false;
                ifield = (uint32_t)(ikey >> 3);
                iwire = (uint32_t)(ikey & 7u);
                if ((ifield == 1 || ifield == 2) && iwire == 0) {
                    uint64_t value = 0;
                    if (!read_varint(bytes, len, &inner, &value)) return false;
                    if (ifield == 1) {
                        view->has_operation = true;
                        view->operation = (uint32_t)value;
                    } else {
                        view->has_fault = true;
                        view->fault = (uint32_t)value;
                    }
                } else if (!skip_wire(bytes, len, &inner, iwire)) {
                    return false;
                }
            }
            index = end;
        } else if (!skip_wire(bytes, len, &index, wire)) {
            return false;
        }
    }
    return true;
}

bool tesla_car_result(const uint8_t *payload, size_t len, uint32_t *result)
{
    size_t index = 0;
    uint64_t key = 0;
    uint64_t n = 0;
    uint64_t inner_key = 0;
    uint64_t status_key = 0;
    uint64_t value = 0;
    size_t end;
    size_t inner;
    if (payload == NULL || len < 2) return false;
    if (!read_varint(payload, len, &index, &key)) return false;
    if (key != ((1u << 3) | 2u)) return false;
    if (!read_varint(payload, len, &index, &n) || index + n > len) return false;
    end = index + (size_t)n;
    inner = index;
    if (!read_varint(payload, len, &inner, &inner_key)) return false;
    if (inner_key != ((1u << 3) | 0u)) return false;
    if (!read_varint(payload, len, &inner, &value) || value > UINT32_MAX) return false;
    if (inner > end) return false;
    (void)status_key;
    if (result) *result = (uint32_t)value;
    return true;
}
