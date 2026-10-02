#include "protocol.h"
#include <errno.h>
#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

static int open_endpoint(const char *interface_name, uint16_t receive_id)
{
    int fd = socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0) return -1;
    struct ifreq request = {0};
    snprintf(request.ifr_name, sizeof request.ifr_name, "%s", interface_name);
    if (ioctl(fd, SIOCGIFINDEX, &request) < 0) goto fail;
    struct can_filter filter = {.can_id = receive_id, .can_mask = CAN_SFF_MASK};
    if (setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, &filter, sizeof filter) < 0)
        goto fail;
    struct sockaddr_can address = {.can_family = AF_CAN,
                                   .can_ifindex = request.ifr_ifindex};
    if (bind(fd, (struct sockaddr *)&address, sizeof address) < 0) goto fail;
    return fd;
fail:
    close(fd);
    return -1;
}

static int send_frame(int fd, const can_frame_t *message)
{
    struct can_frame frame = {.can_id = message->id, .can_dlc = message->len};
    memcpy(frame.data, message->data, message->len);
    return write(fd, &frame, sizeof frame) == (ssize_t)sizeof frame ? 0 : -1;
}

static int receive_frame(int fd, can_frame_t *message)
{
    struct pollfd descriptor = {.fd = fd, .events = POLLIN};
    if (poll(&descriptor, 1, 1000) <= 0) return -1;
    struct can_frame frame;
    if (read(fd, &frame, sizeof frame) != (ssize_t)sizeof frame) return -1;
    if ((frame.can_id & (CAN_EFF_FLAG | CAN_RTR_FLAG | CAN_ERR_FLAG)) ||
        frame.can_dlc > 8) return -1;
    message->id = (uint16_t)(frame.can_id & CAN_SFF_MASK);
    message->len = frame.can_dlc;
    memcpy(message->data, frame.data, frame.can_dlc);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: socketcan_demo vcan0\n");
        return 2;
    }
    int sensor = open_endpoint(argv[1], ECU_DIAGNOSTIC_ID);
    int controller = open_endpoint(argv[1], ECU_TELEMETRY_ID);
    if (sensor < 0 || controller < 0) {
        perror("open SocketCAN interface");
        if (sensor >= 0) close(sensor);
        if (controller >= 0) close(controller);
        return 1;
    }
    ecu_state_t state = {0};
    puts("step,temp_c,overheat,undervoltage,heartbeat_lost,last_sequence");
    for (unsigned step = 0; step < 10; ++step) {
        can_frame_t frame = ecu_encode_telemetry(step >= 5 ? 950 : 250,
                                                 12000, (uint8_t)step);
        can_frame_t received;
        if (send_frame(sensor, &frame) || receive_frame(controller, &received) ||
            ecu_receive(&state, &received, step * 20) != ECU_OK) goto error;
        frame = ecu_encode_diagnostic(&state, step * 20, 100);
        ecu_diagnostic_t feedback = {0};
        if (send_frame(controller, &frame) || receive_frame(sensor, &received) ||
            ecu_decode_diagnostic(&feedback, &received) != ECU_OK) goto error;
        printf("%u,%.1f,%u,%u,%u,%u\n", step,
               state.temperature_decic / 10.0, feedback.overheat,
               feedback.undervoltage, feedback.heartbeat_lost,
               feedback.last_sequence);
    }
    close(sensor);
    close(controller);
    return 0;
error:
    fprintf(stderr, "CAN transfer, timeout, or validation failure: %s\n",
            strerror(errno));
    close(sensor);
    close(controller);
    return 1;
}
