#include "protocol.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    const char *fault = argc > 1 ? argv[1] : "overheat";
    if (argc > 2 || (strcmp(fault, "none") && strcmp(fault, "overheat") &&
                     strcmp(fault, "low-voltage") && strcmp(fault, "dropout"))) {
        fprintf(stderr, "usage: ecu_sim [none|overheat|low-voltage|dropout]\n");
        return 2;
    }

    ecu_state_t controller = {0};
    ecu_diagnostic_t sensor_feedback = {0};
    uint8_t sequence = 0;
    puts("time_ms,sequence,temp_c,supply_mv,overheat,undervoltage,heartbeat_lost,feedback_flags");
    for (uint32_t ms = 0; ms <= 500; ms += 20) {
        bool drop = !strcmp(fault, "dropout") && ms >= 200 && ms <= 360;
        if (!drop) {
            int16_t temp = !strcmp(fault, "overheat") && ms >= 200 && ms <= 360 ? 950 : 250;
            uint16_t voltage = !strcmp(fault, "low-voltage") && ms >= 200 && ms <= 360 ? 10500 : 12000;
            can_frame_t frame = ecu_encode_telemetry(temp, voltage, sequence++);
            if (ecu_receive(&controller, &frame, ms) != ECU_OK) return 1;
        }
        can_frame_t diagnostic = ecu_encode_diagnostic(&controller, ms, 100);
        if (ecu_decode_diagnostic(&sensor_feedback, &diagnostic) != ECU_OK) return 1;
        unsigned feedback_flags = (sensor_feedback.overheat ? 1u : 0u) |
                                  (sensor_feedback.undervoltage ? 2u : 0u) |
                                  (sensor_feedback.heartbeat_lost ? 4u : 0u);
        printf("%u,%u,%.1f,%u,%u,%u,%u,%u\n", ms, controller.sequence,
               controller.temperature_decic / 10.0, controller.supply_mv,
               controller.overheat, controller.undervoltage,
               ecu_heartbeat_lost(&controller, ms, 100), feedback_flags);
    }
    return 0;
}
