#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "traceroute.h" // Function Prototypes

int run_traceroute(int argc, char *argv[]) {
    struct trace_options options;
    trace_parse_arguments(argc, argv, &options);

    // Create raw socket
    int sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (sockfd < 0) {
        perror("Socket creation failed");
        exit(1);
    }

    // Set socket options to include IP header
    int on = 1;
    if (setsockopt(sockfd, IPPROTO_IP, IP_HDRINCL, &on, sizeof(on)) < 0) {
        perror("setsockopt IP_HDRINCL failed");
        exit(1);
    }

    // Set up destination address
    struct sockaddr_in dest_addr;
    memset(&dest_addr, 0, sizeof(dest_addr)); // Zero out destination address struct
    dest_addr.sin_family = AF_INET;          // Use IPv4 family
    if (inet_pton(AF_INET, options.destination, &dest_addr.sin_addr) <= 0) {
        // Convert IP address from text to binary and validate
        fprintf(stderr, "Invalid address: %s\n", options.destination);
        exit(1);
    }

    printf("traceroute to %s, %d hops max\n", options.destination, MAX_HOPS);

    // Main trace loop
    for (int ttl = 1; ttl <= MAX_HOPS; ttl++) {
        char curr_addr[INET_ADDRSTRLEN] = {0}; // To store the IP address of the current hop
        double rtts[NUM_PROBES];              // Array to store RTTs for each probe
        int reached_dest = 0;                 // Flag to indicate if destination is reached

        // Send probes for the current TTL
        for (int probe = 0; probe < NUM_PROBES; probe++) {
            if (trace_send_probe(sockfd, &dest_addr, ttl, probe) < 0) {
                // Skip to next probe if sending fails
                continue;
            }

            // Receive response for the probe
            if (trace_receive_probe(sockfd, &rtts[probe], curr_addr) < 0) {
                // Mark as timeout if no response
                rtts[probe] = -1;
                continue;
            }

            // Check if the current hop is the destination
            if (strcmp(curr_addr, options.destination) == 0) {
                reached_dest = 1;
            }
        }

        // Print results for the current hop
        printf("%2d  ", ttl);
        if (curr_addr[0] == '\0') {
            // If no address was recorded for this hop
            printf("* * *\n");
        } else {
            // Print the IP address of the current hop
            printf("%s  ", curr_addr);
            for (int i = 0; i < NUM_PROBES; i++) {
                if (rtts[i] < 0) {
                    // Timeout for this probe
                    printf("*  ");
                } else {
                    // Print RTT for this probe
                    printf("%.3fms  ", rtts[i]);
                }
            }
            printf("\n");
        }

        if (reached_dest) {
            // Exit loop if destination is reached
            break;
        }
    }

    close(sockfd); // Close the socket before exiting
    return 0;
}

void trace_parse_arguments(int argc, char *argv[], struct trace_options *options) {
    int opt;
    options->destination = NULL; // Initialize destination to NULL

    while ((opt = getopt(argc, argv, "a:")) != -1) {
        switch (opt) {
            case 'a':
                options->destination = optarg; // Store destination address
            break;
            default:
                // Print usage information for invalid arguments
                    fprintf(stderr, "Usage: %s -a <destination>\n", argv[0]);
            exit(1);
        }
    }

    if (!options->destination) {
        // Ensure destination address is provided
        fprintf(stderr, "Destination address (-a) is required\n");
        exit(1);
    }
}

unsigned short trace_calculate_checksum(unsigned short *addr, int len) {
    int nleft = len;            // Number of bytes left to process
    int sum = 0;                // Accumulator for the checksum
    unsigned short *w = addr;   // Pointer to the data buffer
    unsigned short answer = 0;  // Final checksum

    while (nleft > 1) {
        // Add 16-bit chunks of data to the sum
        sum += *w++;
        nleft -= 2;
    }

    if (nleft == 1) {
        // Handle any remaining byte
        *(unsigned char *)(&answer) = *(unsigned char *)w;
        sum += answer;
    }

    // Fold 32-bit sum to 16 bits and take the one's complement
    sum = (sum >> 16) + (sum & 0xFFFF);
    sum += (sum >> 16);
    answer = ~sum;
    return answer;
}

int trace_send_probe(int sockfd, const struct sockaddr_in *dest_addr, int ttl, int seq) {
    struct trace_packet pkt;
    memset(&pkt, 0, sizeof(pkt)); // Zero out the packet struct

    // Build IP header
    memset(pkt.payload, 0, sizeof(pkt.payload)); // Initialize payload with garbage value for safety
    pkt.ip.ip_v = 4;                             // IPv4 version
    pkt.ip.ip_hl = 5;                            // Header length (5 words = 20 bytes)
    pkt.ip.ip_tos = 0;                           // Type of service
    pkt.ip.ip_len = htons(sizeof(struct trace_packet)); // Total packet length
    pkt.ip.ip_id = htons(getpid());              // Identification (using process ID)
    pkt.ip.ip_off = 0;                           // Fragment offset
    pkt.ip.ip_ttl = ttl;                         // Time-to-live value
    pkt.ip.ip_p = IPPROTO_ICMP;                  // Protocol (ICMP)
    pkt.ip.ip_src.s_addr = INADDR_ANY;           // Source address (let kernel choose)
    pkt.ip.ip_dst = dest_addr->sin_addr;         // Destination address
    pkt.ip.ip_sum = 0;                           // Reset checksum
    pkt.ip.ip_sum = trace_calculate_checksum((unsigned short *)&pkt.ip, sizeof(struct ip));

    // Build ICMP header
    pkt.icmp.type = ICMP_ECHO;                   // Echo request
    pkt.icmp.code = 0;                           // Code 0 for Echo request
    pkt.icmp.un.echo.id = getpid();              // Identifier (using process ID)
    pkt.icmp.un.echo.sequence = seq;             // Sequence number
    pkt.icmp.checksum = 0;                       // Reset checksum
    pkt.icmp.checksum = trace_calculate_checksum((unsigned short *)&pkt.icmp,
                                           sizeof(struct icmphdr) + sizeof(pkt.payload));

    // Attempt send packet
    int bytes_sent = sendto(sockfd, &pkt, sizeof(pkt), 0,
                 (struct sockaddr *)dest_addr, sizeof(*dest_addr));

    if (bytes_sent < 0) {
        perror("Failed to send packet");
        return -1;
    }
    if (bytes_sent != sizeof(pkt)) {
        fprintf(stderr, "Warning: Partial packet sent (%d/%lu bytes)\n", bytes_sent, sizeof(pkt));
        return -1;
    }

    return bytes_sent;
}

int trace_receive_probe(int sockfd, double *rtt, char *ip_str) {
    struct timeval start, end; // Time structures for RTT calculation
    char recv_buf[512];        // Buffer to store the received packet
    struct sockaddr_in recv_addr; // Address of the sender
    socklen_t addr_len = sizeof(recv_addr); // Length of the sender's address
    struct pollfd pfd = {sockfd, POLLIN, 0}; // Poll structure to wait for data

    gettimeofday(&start, NULL); // Record the start time

    // Wait for response with timeout
    if (poll(&pfd, 1, TRACE_RECV_TIMEOUT) <= 0) {
        return -1;
    }

    // Receive the packet
    int bytes = recvfrom(sockfd, recv_buf, sizeof(recv_buf), 0,
                        (struct sockaddr *)&recv_addr, &addr_len);

    if (bytes < 0) {
        return -1; // Error receiving the packet
    }

    struct ip *ip_hdr = (struct ip *)recv_buf;
    if ((size_t)bytes < (ip_hdr->ip_hl << 2) + sizeof(struct icmphdr)) {
        return -1; // Packet is too small
    }

    // Extract IP and ICMP headers from the received packet
    struct icmphdr *icmp_hdr = (struct icmphdr *)(recv_buf + (ip_hdr->ip_hl * 4));

    // Check for both TIME_EXCEEDED and ECHO_REPLY messages
    if (icmp_hdr->type != ICMP_TIME_EXCEEDED &&
        !(icmp_hdr->type == ICMP_ECHOREPLY && icmp_hdr->un.echo.id == getpid())) {
        return -1;  // Not the response we're looking for
    }

    gettimeofday(&end, NULL);
    *rtt = (end.tv_sec - start.tv_sec) * 1000.0 +
           (end.tv_usec - start.tv_usec) / 1000.0;

    // Convert IP address to string
    inet_ntop(AF_INET, &(recv_addr.sin_addr), ip_str, INET_ADDRSTRLEN);

    return 0;
}

#ifdef STANDALONE
int main(int argc, char *argv[]) {
    return run_traceroute(argc, argv);
}
#endif