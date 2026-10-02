#ifndef ECU_PROTOCOL_H
#define ECU_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

#define ECU_TELEMETRY_ID 0x180u
#define ECU_DIAGNOSTIC_ID 0x181u
#define ECU_FRAME_LEN 8u

typedef struct {
    uint16_t id;
    uint8_t len;
    uint8_t data[8];
} can_frame_t;

typedef enum {
    ECU_OK = 0,
    ECU_BAD_ID,
    ECU_BAD_LENGTH,
    ECU_BAD_CRC
} ecu_result_t;

typedef struct {
    int16_t temperature_decic;
    uint16_t supply_mv;
    uint8_t sequence;
    uint32_t last_rx_ms;
    bool received;
    bool overheat;
    bool undervoltage;
} ecu_state_t;

typedef struct {
    bool overheat;
    bool undervoltage;
    bool heartbeat_lost;
    uint8_t last_sequence;
} ecu_diagnostic_t;

can_frame_t ecu_encode_telemetry(int16_t temperature_decic, uint16_t supply_mv,
                                 uint8_t sequence);
ecu_result_t ecu_receive(ecu_state_t *state, const can_frame_t *frame,
                         uint32_t now_ms);
bool ecu_heartbeat_lost(const ecu_state_t *state, uint32_t now_ms,
                        uint32_t timeout_ms);
can_frame_t ecu_encode_diagnostic(const ecu_state_t *state, uint32_t now_ms,
                                  uint32_t timeout_ms);
ecu_result_t ecu_decode_diagnostic(ecu_diagnostic_t *diagnostic,
                                   const can_frame_t *frame);

#endif
