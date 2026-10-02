#include "protocol.h"

static uint8_t crc8(const can_frame_t *frame)
{
    uint8_t crc = 0;
    uint8_t bytes[9];
    bytes[0] = (uint8_t)(frame->id & 0xffu);
    bytes[1] = (uint8_t)(frame->id >> 8);
    for (unsigned i = 0; i < 7; ++i) bytes[i + 2] = frame->data[i];
    for (unsigned i = 0; i < 9; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            if (crc & 0x80u) crc = (uint8_t)(((unsigned)crc << 1) ^ 0x07u);
            else crc = (uint8_t)((unsigned)crc << 1);
        }
    }
    return crc;
}

can_frame_t ecu_encode_telemetry(int16_t temperature_decic, uint16_t supply_mv,
                                 uint8_t sequence)
{
    can_frame_t frame = { .id = ECU_TELEMETRY_ID, .len = ECU_FRAME_LEN,
                          .data = {0} };
    uint16_t raw_temp = (uint16_t)temperature_decic;
    frame.data[0] = (uint8_t)(raw_temp & 0xffu);
    frame.data[1] = (uint8_t)(raw_temp >> 8);
    frame.data[2] = (uint8_t)(supply_mv & 0xffu);
    frame.data[3] = (uint8_t)(supply_mv >> 8);
    frame.data[4] = sequence;
    frame.data[7] = crc8(&frame);
    return frame;
}

ecu_result_t ecu_receive(ecu_state_t *state, const can_frame_t *frame,
                         uint32_t now_ms)
{
    if (frame->id != ECU_TELEMETRY_ID) return ECU_BAD_ID;
    if (frame->len != ECU_FRAME_LEN) return ECU_BAD_LENGTH;
    if (frame->data[7] != crc8(frame)) return ECU_BAD_CRC;

    uint16_t raw_temp = (uint16_t)frame->data[0] | (uint16_t)(frame->data[1] << 8);
    state->temperature_decic = (int16_t)raw_temp;
    state->supply_mv = (uint16_t)frame->data[2] | (uint16_t)(frame->data[3] << 8);
    state->sequence = frame->data[4];
    state->last_rx_ms = now_ms;
    state->received = true;
    state->overheat = state->temperature_decic >= 800;
    state->undervoltage = state->supply_mv < 11000;
    return ECU_OK;
}

bool ecu_heartbeat_lost(const ecu_state_t *state, uint32_t now_ms,
                        uint32_t timeout_ms)
{
    return !state->received || (uint32_t)(now_ms - state->last_rx_ms) > timeout_ms;
}

can_frame_t ecu_encode_diagnostic(const ecu_state_t *state, uint32_t now_ms,
                                  uint32_t timeout_ms)
{
    can_frame_t frame = { .id = ECU_DIAGNOSTIC_ID, .len = ECU_FRAME_LEN,
                          .data = {0} };
    frame.data[0] = (uint8_t)((state->overheat ? 1u : 0u) |
                              (state->undervoltage ? 2u : 0u) |
                              (ecu_heartbeat_lost(state, now_ms, timeout_ms) ? 4u : 0u));
    frame.data[1] = state->sequence;
    frame.data[7] = crc8(&frame);
    return frame;
}

ecu_result_t ecu_decode_diagnostic(ecu_diagnostic_t *diagnostic,
                                   const can_frame_t *frame)
{
    if (frame->id != ECU_DIAGNOSTIC_ID) return ECU_BAD_ID;
    if (frame->len != ECU_FRAME_LEN) return ECU_BAD_LENGTH;
    if (frame->data[7] != crc8(frame)) return ECU_BAD_CRC;
    diagnostic->overheat = (frame->data[0] & 1u) != 0;
    diagnostic->undervoltage = (frame->data[0] & 2u) != 0;
    diagnostic->heartbeat_lost = (frame->data[0] & 4u) != 0;
    diagnostic->last_sequence = frame->data[1];
    return ECU_OK;
}
