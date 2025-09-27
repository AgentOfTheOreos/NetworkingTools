#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "ping.h"            // Function prototypes

// Global vars for statistics
volatile int packets_sent = 0;
volatile int packets_received = 0;
struct timeval start_time;
double min_rtt = -1;
double max_rtt = -1;
double total_rtt = 0;
struct sockaddr_storage dest_addr;
socklen_t addr_len;


void ping_signal_handler(int signo) {
    if (signo == SIGINT) {
        // Print ping statistics (implementation of print_statistics not provided in this code)
        ping_print_statistics();
        // Exit the program with status 0
        exit(0);
    }
}


unsigned short ping_calculate_checksum(unsigned short *addr, int len) {
    int nleft = len;           // Remaining bytes to process
    int sum = 0;               // Accumulator for checksum calculation
    unsigned short *w = addr;  // Pointer to the data buffer
    unsigned short answer = 0; // Resulting checksum

    // Add 16-bit words to the sum
    while (nleft > 1) {
        sum += *w++;
        nleft -= 2;
    }

    // Handle any remaining byte
    if (nleft == 1) {
        *(unsigned char *)(&answer) = *(unsigned char *)w; // Copy last byte
        sum += answer;
    }

    // Fold 32-bit sum to 16 bits by adding carry bits
    sum = (sum >> 16) + (sum & 0xFFFF);
    sum += (sum >> 16);
    answer = ~sum; // One's complement of the result
    return answer;
}

void ping_parse_arguments(int argc, char *argv[], struct ping_options *options) {
    int opt; // Option identifier

    // Initialize default values
    options->count = -1;  // Infinite pings by default
    options->flood = 0;   // Flood mode disabled by default
    options->address = NULL;
    options->type = 0;

    // Parse options using getopt
    while ((opt = getopt(argc, argv, "a:t:c:f")) != -1) {
        switch (opt) {
            case 'a':
                options->address = optarg; // Target address
            break;
            case 't':
                options->type = atoi(optarg); // IPv4 (4) or IPv6 (6)
            if (options->type != 4 && options->type != 6) {
                fprintf(stderr, "Invalid type. Must be 4 or 6\n");
                exit(1);
            }
            break;
            case 'c':
                options->count = atoi(optarg); // Number of pings
            if (options->count <= 0) {
                fprintf(stderr, "Count must be positive\n");
                exit(1);
            }
            break;
            case 'f':
                options->flood = 1; // Enable flood mode
            break;
            default:
                fprintf(stderr, "Usage: %s -a <address> -t <4|6> [-c count] [-f]\n", argv[0]);
            exit(1);
        }
    }

	// Ensure required options are provided
	if (!options->address || !options->type) {
    	fprintf(stderr, "Address (-a) and type (-t) are required\n");
    	exit(1);
	}

	// Validate the address against the specified type
	if (!validate_address(options->address, options->type)) {
    	fprintf(stderr, "Invalid address '%s' for the specified type %d\n", options->address, options->type);
    	exit(1);
	}
}

int ping_setup_socket(struct ping_options *options) {
    int sockfd;               // File descriptor for the socket
    struct addrinfo hints, *result;

    // Initialize the addrinfo hints structure
    memset(&hints, 0, sizeof(hints));
	if (options->type == 4) {
    	hints.ai_family = AF_INET;        // IPv4
    	hints.ai_protocol = IPPROTO_ICMP; // ICMP protocol
	} else if (options->type == 6) {
    	hints.ai_family = AF_INET6;         // IPv6
    	hints.ai_protocol = IPPROTO_ICMPV6; // ICMPv6 protocol
	} else {
    	fprintf(stderr, "Invalid type. Must be 4 (IPv4) or 6 (IPv6)\n");
    	exit(1);
}

    // Resolve the address
    int ret = getaddrinfo(options->address, NULL, &hints, &result);
    if (ret != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(ret));
        return -1;
    }

    // Create a raw socket
    sockfd = socket(result->ai_family, SOCK_RAW, result->ai_protocol);
    if (sockfd < 0) {
        perror("Socket creation failed");
        freeaddrinfo(result);
        return -1;
    }

    // Copy destination address and length
    memcpy(&dest_addr, result->ai_addr, result->ai_addrlen);
    addr_len = result->ai_addrlen;

    // Free the addrinfo structure
    freeaddrinfo(result);
    return sockfd;
}

int ping_send_ping(int sockfd, struct ping_options *options, int seq) {
    if (options->type == 4) {
        struct ping_pkt packet; // IPv4 packet struct
        memset(&packet, 0, sizeof(packet));

        // Fill ICMP header fields
        packet.hdr.type = ICMP_ECHO;       // ICMP Echo Request
        packet.hdr.code = 0;               // Code 0 for Echo Request
        packet.hdr.un.echo.id = getpid();  // Unique identifier (process ID)
        packet.hdr.un.echo.sequence = seq; // Sequence number

        // Fill payload with pattern 0xA5
        memset(packet.msg, 0xA5, sizeof(packet.msg));

        // Calculate checksum
        packet.hdr.checksum = 0;
        packet.hdr.checksum = ping_calculate_checksum((unsigned short *)&packet, sizeof(packet));

        // Send packet
        return sendto(sockfd, &packet, sizeof(packet), 0,
                      (struct sockaddr *)&dest_addr, addr_len);
    } else {
        struct ping_pkt6 packet; // IPv6 packet struct
        memset(&packet, 0, sizeof(packet));

        // Fill ICMPv6 header fields
        packet.hdr.icmp6_type = ICMP6_ECHO_REQUEST; // ICMPv6 Echo Request
        packet.hdr.icmp6_code = 0;                  // Code 0 for Echo Request
        packet.hdr.icmp6_id = getpid();             // Unique identifier (process ID)
        packet.hdr.icmp6_seq = seq;                 // Sequence number

        // Fill payload with pattern 0xA5
        memset(packet.msg, 0xA5, sizeof(packet.msg));

        // Send packet
        return sendto(sockfd, &packet, sizeof(packet), 0,
                      (struct sockaddr *)&dest_addr, addr_len);
    }
}

int ping_receive_ping(int sockfd, struct ping_options *options, struct timeval *send_time) {
    char recv_buf[PING_PKT_SIZE + sizeof(struct ip) + 1]; // Buffer for received packet
    struct sockaddr_storage recv_addr;                   // Address of the sender
    socklen_t recv_len = sizeof(recv_addr);              // Length of the address
    struct timeval recv_time;                            // Time of reception

    // Receive packet
    int bytes = recvfrom(sockfd, recv_buf, sizeof(recv_buf), 0,
                         (struct sockaddr *)&recv_addr, &recv_len);

    if (bytes < 0) {
        return -1; // Error receiving packet
    }

    // Compute RTT
    gettimeofday(&recv_time, NULL);
    double rtt = ping_get_time_ms(send_time, &recv_time);

    // Update RTT statistics
    if (min_rtt < 0 || rtt < min_rtt) min_rtt = rtt;
    if (max_rtt < 0 || rtt > max_rtt) max_rtt = rtt;
    total_rtt += rtt;

    // Print packet info
    char addr_str[INET6_ADDRSTRLEN]; // Buffer for address string
    void *addr_ptr;

    if (options->type == 4) {
        struct icmphdr *icmp = (struct icmphdr *)(recv_buf + sizeof(struct ip));
        addr_ptr = &((struct sockaddr_in *)&recv_addr)->sin_addr;
        inet_ntop(AF_INET, addr_ptr, addr_str, sizeof(addr_str)); // Convert address to string
        printf("%lu bytes from %s: icmp_seq=%d ttl=%d time=%.3f ms\n",
               bytes - sizeof(struct ip), addr_str,
               icmp->un.echo.sequence, ((struct ip *)recv_buf)->ip_ttl, rtt);
    } else {
        struct icmp6_hdr *icmp6 = (struct icmp6_hdr *)recv_buf;
        addr_ptr = &((struct sockaddr_in6 *)&recv_addr)->sin6_addr;
        inet_ntop(AF_INET6, addr_ptr, addr_str, sizeof(addr_str)); // Convert address to string
        printf("%d bytes from %s: icmp_seq=%d time=%.3f ms\n",
               bytes, addr_str, icmp6->icmp6_seq, rtt);
    }

    return 0; // Successfully processed packet
}


void ping_print_statistics() {
    struct timeval end_time;
    gettimeofday(&end_time, NULL);
    double total_time = ping_get_time_ms(&start_time, &end_time);

    char addr_str[INET6_ADDRSTRLEN];
    void *addr_ptr;
    if (((struct sockaddr *)&dest_addr)->sa_family == AF_INET) {
        addr_ptr = &((struct sockaddr_in *)&dest_addr)->sin_addr;
    } else {
        addr_ptr = &((struct sockaddr_in6 *)&dest_addr)->sin6_addr;
    }
    inet_ntop(((struct sockaddr *)&dest_addr)->sa_family, addr_ptr, addr_str, sizeof(addr_str));

    // Print overall statistics
    printf("\n--- %s ping statistics ---\n", addr_str);
    printf("%d packets transmitted, %d received, %.1f%% packet loss, time %.2fms\n",
           packets_sent,
           packets_received,
           100.0 * (packets_sent - packets_received) / packets_sent,
           total_time);

    if (packets_received > 0) {
        // Print RTT metrics
        printf("rtt min/avg/max = %.3f/%.3f/%.3f ms\n",
               min_rtt, total_rtt / packets_received, max_rtt);
    }
}

double ping_get_time_ms(struct timeval *t1, struct timeval *t2) {
    return (t2->tv_sec - t1->tv_sec) * 1000.0 + // Convert seconds to milliseconds
           (t2->tv_usec - t1->tv_usec) / 1000.0; // Convert microseconds to milliseconds
}

int validate_address(const char *address, int type) {
    char buf[sizeof(struct in6_addr)];
    if (type == 4) {
        return inet_pton(AF_INET, address, buf);
    } else if (type == 6) {
        return inet_pton(AF_INET6, address, buf);
    }
    return 0; // Invalid type
}

int run_ping(int argc, char *argv[]) {
    struct ping_options options;
    ping_parse_arguments(argc, argv, &options);

    // Set up signal handler
    signal(SIGINT, ping_signal_handler);
    gettimeofday(&start_time, NULL);

    // Create and setup socket
    int sockfd = ping_setup_socket(&options);
    if (sockfd < 0) {
        exit(1);
    }

    // Print initial message
    char addr_str[INET6_ADDRSTRLEN];
    if (options.type == 4) {
        inet_ntop(AF_INET, &((struct sockaddr_in *)&dest_addr)->sin_addr,
                 addr_str, sizeof(addr_str));
    } else {
        inet_ntop(AF_INET6, &((struct sockaddr_in6 *)&dest_addr)->sin6_addr,
                 addr_str, sizeof(addr_str));
    }
    printf("Pinging %s with %d bytes of data:\n", addr_str, PING_PKT_SIZE);

    // Set up poll structure
    struct pollfd pfd;
    pfd.fd = sockfd;
    pfd.events = POLLIN;

    int seq = 0;
    while (options.count == -1 || packets_sent < options.count) {
        struct timeval send_time;
        gettimeofday(&send_time, NULL);

        // Send ping
        if (ping_send_ping(sockfd, &options, seq++) < 0) {
            perror("Failed to send ping");
            continue;
        }
        packets_sent++;

        // Wait for reply
        int poll_result = poll(&pfd, 1, PING_RECV_TIMEOUT);

        if (poll_result < 0) {
            perror("Poll failed");
            break;
        } else if (poll_result == 0) {
            printf("Request timed out\n");
            continue;
        } else {
            if (ping_receive_ping(sockfd, &options, &send_time) == 0) {
                packets_received++;
            }
        }

        // Delay between pings unless flood is enabled
        if (!options.flood) {
            sleep(1);
        }
    }

    ping_print_statistics();
    close(sockfd);
    return 0;
}

#ifdef STANDALONE
int main(int argc, char *argv[]) {
    return run_ping(argc, argv);
}
#endif