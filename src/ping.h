#ifndef PING_H
#define PING_H

#include <signal.h>          // Signal Handling: https://en.cppreference.com/w/c/program/signal
#include <time.h>            // Date and Time: https://en.cppreference.com/w/c/chrono/time
#include <sys/time.h>        // Time Types: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_time.h.html
#include <sys/types.h>       // Data Types: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_types.h.html
#include <sys/socket.h>      // Socket Interfaces: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_socket.h.html
#include <netinet/in.h>      // Internet Address Family: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/netinet_in.h.html
#include <netinet/ip.h>      // IP Header Definitions: https://man7.org/linux/man-pages/man7/ip.7.html
#include <netinet/ip_icmp.h> // ICMP Header Definitions: https://man7.org/linux/man-pages/man7/icmp.7.html
#include <netinet/icmp6.h>   // ICMPv6 Header Definitions: https://man7.org/linux/man-pages/man7/icmp6.7.html
#include <arpa/inet.h>       // Definitions for Internet Operations: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/arpa_inet.h.html
#include <netdb.h>           // Network Database Operations: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/netdb.h.html
#include <poll.h>            // Polling for Events: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/poll.h.html
#include <errno.h>           // Error Codes: https://en.cppreference.com/w/c/error/errno

// Constants
#define PING_PKT_SIZE 64
#define PING_RECV_TIMEOUT 10000
#define ICMP_HEADER_LEN 8

// Struct for ping packet
struct ping_pkt {
    struct icmphdr hdr;
    char msg[PING_PKT_SIZE - sizeof(struct icmphdr)];
};

// Struct for IPv6 ping packet
struct ping_pkt6 {
    struct icmp6_hdr hdr;
    char msg[PING_PKT_SIZE - sizeof(struct icmp6_hdr)];
};

// Struct to hold program options
struct ping_options {
    char *address;
    int type;       // 4 or 6 for IPv4/IPv6
    int count;      // -1 for infinite
    int flood;
};

/**
 * Parses command-line arguments and populates the ping_options structure.
 *
 * @param argc Number of command-line arguments.
 * @param argv Array of command-line argument strings.
 * @param options Pointer to the ping_options structure to store parsed values.
 *
 * @note Exits the program with an error message if invalid arguments are provided.
 */
void ping_parse_arguments(int argc, char *argv[], struct ping_options *options);
/**
 * calculate_checksum - Computes the Internet Checksum.
 *
 * @addr: Pointer to the data buffer for which the checksum is to be calculated.
 * @len: The length of the data buffer in bytes.
 *
 * Returns:
 * An unsigned short value representing the computed checksum.
 *
 * This function calculates the Internet Checksum for a given buffer. It sums
 * up 16-bit words, handles any remaining byte, and folds the result into a
 * 16-bit value. The result is then complemented to produce the final checksum.
 *
 * This checksum is typically used for IP and ICMP headers to ensure data integrity.
 */
unsigned short ping_calculate_checksum(unsigned short *addr, int len);
/**
 * Prints a summary of ping statistics, including packet loss and RTT metrics.
 */
void ping_print_statistics(void);
/**
 * Handles the SIGINT signal (e.g., triggered by Ctrl+C).
 * This function prints ping statistics and exits the program smoothly.
 *
 * @param signo The signal number received (expected to be SIGINT).
 */
void ping_signal_handler(int signo);
/**
 * Computes the time difference between two timeval structures in milliseconds.
 *
 * @param t1 Pointer to the start time.
 * @param t2 Pointer to the end time.
 * @return Time difference in milliseconds.
 */
double ping_get_time_ms(struct timeval *t1, struct timeval *t2);
/**
 * Sets up a raw socket for ICMP communication and resolves the destination address.
 *
 * @param options Pointer to the ping_options structure containing user-specified settings.
 * @return The file descriptor for the created socket, or -1 on failure.
 */
int ping_setup_socket(struct ping_options *options);
/**
 * Sends an ICMP or ICMPv6 echo request packet.
 *
 * @param sockfd File descriptor for the raw socket.
 * @param options Pointer to the ping_options structure containing configuration (e.g., type, address).
 * @param seq Sequence number for the ICMP packet.
 * @return Number of bytes sent, or -1 on failure.
 */
int ping_send_ping(int sockfd, struct ping_options *options, int seq);
/**
 * Receives and processes an ICMP or ICMPv6 echo reply.
 *
 * @param sockfd File descriptor for the raw socket.
 * @param options Pointer to the ping_options structure containing configuration (e.g., type).
 * @param send_time Pointer to the timeval structure representing the time the packet was sent.
 * @return 0 on success, or -1 on failure.
 */
int ping_receive_ping(int sockfd, struct ping_options *options, struct timeval *send_time);
int validate_address(const char *address, int type);
int run_ping(int argc, char *argv[]);
#endif // PING_H