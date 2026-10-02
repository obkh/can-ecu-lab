#include "protocol.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    ecu_state_t state = {0};
    assert(ecu_heartbeat_lost(&state, 0, 100));
    can_frame_t frame = ecu_encode_telemetry(-55, 12000, 42);
    assert(frame.data[7] == 0x87u); /* fixed protocol vector */
    assert(ecu_receive(&state, &frame, 10) == ECU_OK);
    assert(state.temperature_decic == -55 && state.supply_mv == 12000);
    assert(state.sequence == 42 && !state.overheat && !state.undervoltage);
    assert(!ecu_heartbeat_lost(&state, 110, 100));
    assert(ecu_heartbeat_lost(&state, 111, 100));
    frame.data[0] ^= 1;
    assert(ecu_receive(&state, &frame, 20) == ECU_BAD_CRC);
    assert(state.last_rx_ms == 10);
    frame = ecu_encode_telemetry(800, 10999, 43);
    assert(ecu_receive(&state, &frame, 30) == ECU_OK);
    assert(state.overheat && state.undervoltage);
    frame.len = 7;
    assert(ecu_receive(&state, &frame, 40) == ECU_BAD_LENGTH);
    frame.len = 8;
    frame.id = 0x181;
    assert(ecu_receive(&state, &frame, 40) == ECU_BAD_ID);
    can_frame_t diagnostic = ecu_encode_diagnostic(&state, 150, 100);
    assert(diagnostic.data[7] == 0x42u);
    ecu_diagnostic_t feedback = {0};
    assert(ecu_decode_diagnostic(&feedback, &diagnostic) == ECU_OK);
    assert(feedback.overheat && feedback.undervoltage && feedback.heartbeat_lost);
    assert(feedback.last_sequence == 43);
    diagnostic.data[0] ^= 1;
    assert(ecu_decode_diagnostic(&feedback, &diagnostic) == ECU_BAD_CRC);
    puts("protocol tests passed");
    return 0;
}
