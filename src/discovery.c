#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "discovery.h" // Function Prototypes

int run_discovery(int argc, char *argv[]) {
    // Declare a struct to hold scan options
    struct discovery_scan_options options;

    // Parse command-line arguments for IP address and subnet mask
    discovery_parse_arguments(argc, argv, &options);

    // Create a raw socket for sending ICMP packets
    int sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (sockfd < 0) {
        perror("Socket creation failed");
        exit(1);
    }

    // Convert the provided IP address to network format
    struct in_addr network_addr;
    if (inet_pton(AF_INET, options.ip_address, &network_addr) <= 0) {
        fprintf(stderr, "Invalid IP address\n");
        exit(1);
    }

    // Calculate the start and end of the network range
    uint32_t network = ntohl(network_addr.s_addr); // Convert to host byte order
    uint32_t mask = 0xffffffff << (32 - options.subnet_mask); // Calculate the subnet mask
    uint32_t start_ip = network & mask; // Calculate the start of the subnet range
    uint32_t end_ip = start_ip + (1 << (32 - options.subnet_mask)) - 1; // End of the subnet

    printf("scanning %s/%d:\n", options.ip_address, options.subnet_mask);

    // Iterate through all IP addresses in the range and check if they are active
    for (uint32_t curr_ip = start_ip; curr_ip <= end_ip; curr_ip++) {
        struct in_addr addr;
        addr.s_addr = htonl(curr_ip); // Convert to network byte order
        char ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &addr, ip_str, INET_ADDRSTRLEN); // Convert IP to string

        // Check if the current host is active
        if (discovery_is_host_active(sockfd, ip_str)) {
            printf("%s\n", ip_str); // Print active hosts
        }
    }

    printf("Scan complete!\n");

    // Close the socket before exiting
    close(sockfd);
    return 0;
}

void discovery_parse_arguments(int argc, char *argv[], struct discovery_scan_options *options) {
    int opt;
    options->ip_address = NULL; // Initialize IP address
    options->subnet_mask = -1; // Initialize subnet mask

    // Parse command-line arguments using getopt
    while ((opt = getopt(argc, argv, "a:c:")) != -1) {
        switch (opt) {
            case 'a':
                options->ip_address = optarg; // Store IP address
            break;
            case 'c':
                options->subnet_mask = atoi(optarg); // Convert subnet mask to integer
            if (options->subnet_mask < 0 || options->subnet_mask > 32) {
                fprintf(stderr, "Invalid subnet mask (must be 0-32)\n");
                exit(1);
            }
            break;
            default:
                fprintf(stderr, "Usage: %s -a <ip> -c <subnet_mask>\n", argv[0]);
            exit(1);
        }
    }

    // Ensure both IP address and subnet mask are provided
    if (!options->ip_address || options->subnet_mask == -1) {
        fprintf(stderr, "Both IP address (-a) and subnet mask (-c) are required\n");
        exit(1);
    }
}

unsigned short discovery_calculate_checksum(unsigned short *addr, int len) {
    int nleft = len;           // Number of bytes left to process
    int sum = 0;               // Accumulator for the checksum
    unsigned short *w = addr;  // Pointer to the data buffer
    unsigned short answer = 0; // Final checksum

    // Process 16-bit chunks of the buffer
    while (nleft > 1) {
        sum += *w++; // Add each 16-bit chunk to the sum
        nleft -= 2;
    }

    // Handle the remaining byte, if any
    if (nleft == 1) {
        *(unsigned char *)(&answer) = *(unsigned char *)w; // Treat last byte as 16-bit
        sum += answer;
    }

    // Fold the sum into 16 bits and take the one's complement
    sum = (sum >> 16) + (sum & 0xFFFF); // Fold high-order bits
    sum += (sum >> 16);                // Add carry bits
    answer = ~sum;                     // Take one's complement
    return answer;
}


int discovery_send_ping(int sockfd, struct sockaddr_in *dest_addr) {
    struct discovery_ping_pkt packet; // Packet structure
    memset(&packet, 0, sizeof(packet)); // Clear packet memory

    // Fill ICMP header
    packet.hdr.type = ICMP_ECHO;      // Echo request type
    packet.hdr.code = 0;              // No code for echo requests
    packet.hdr.un.echo.id = getpid(); // Use process ID as identifier
    packet.hdr.un.echo.sequence = 0; // Sequence number (can increment if needed)

    // Fill the packet payload with a pattern
    memset(packet.msg, 0xa5, sizeof(packet.msg)); // Fill with dummy data

    // Calculate and set checksum
    packet.hdr.checksum = 0;
    packet.hdr.checksum = discovery_calculate_checksum((unsigned short *)&packet, sizeof(packet));

    // Send the ICMP packet
    return sendto(sockfd, &packet, sizeof(packet), 0,
                 (struct sockaddr *)dest_addr, sizeof(*dest_addr));
}


int discovery_is_host_active(int sockfd, const char *ip_addr) {
    struct sockaddr_in dest_addr; // Destination address structure
    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family = AF_INET; // IPv4
    inet_pton(AF_INET, ip_addr, &dest_addr.sin_addr); // Convert IP string to binary

    // Send an ICMP echo request (ping)
    if (discovery_send_ping(sockfd, &dest_addr) < 0) {
        return 0; // Sending failed, host is considered inactive
    }

    // Wait for a response using poll
    struct pollfd pfd;
    pfd.fd = sockfd;
    pfd.events = POLLIN;

    if (poll(&pfd, 1, DISC_RECV_TIMEOUT) <= 0) {
        return 0; // Timeout or no response, host is inactive
    }

    // Receive the ICMP response
    char recv_buf[512];
    struct sockaddr_in recv_addr;
    socklen_t addr_len = sizeof(recv_addr);

    if (recvfrom(sockfd, recv_buf, sizeof(recv_buf), 0,
                 (struct sockaddr *)&recv_addr, &addr_len) < 0) {
        return 0; // Receiving failed, host is inactive
                 }

    // If we get here, a valid response was received, so the host is active
    return 1;
}

#ifdef STANDALONE
int main(int argc, char *argv[]) {
    return run_discovery(argc, argv);
}
#endif