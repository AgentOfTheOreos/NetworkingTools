#ifndef TRACEROUTE_H
#define TRACEROUTE_H

#include <sys/time.h>        // Time Types: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_time.h.html
#include <sys/types.h>       // Data Types: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_types.h.html
#include <sys/socket.h>      // Socket Interfaces: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_socket.h.html
#include <netinet/in.h>      // Internet Address Family: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/netinet_in.h.html
#include <netinet/ip.h>      // IP Header Definitions: https://man7.org/linux/man-pages/man7/ip.7.html
#include <netinet/ip_icmp.h> // ICMP Header Definitions: https://man7.org/linux/man-pages/man7/icmp.7.html
#include <arpa/inet.h>       // Definitions for Internet Operations: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/arpa_inet.h.html
#include <poll.h>            // Polling for Events: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/poll.h.html

#define MAX_HOPS 30
#define NUM_PROBES 3
#define TRACE_RECV_TIMEOUT 1000  // 1 second timeout
#define TRACE_PACKET_SIZE 64

// Struct for command line options
struct trace_options {
    char *destination;  // Destination address for traceroute
};

// Struct for packet header
struct trace_packet {
    struct ip ip;                  // IPv4 header
    struct icmphdr icmp;           // ICMP header
    char payload[TRACE_PACKET_SIZE - sizeof(struct ip) - sizeof(struct icmphdr)];
};

// Function prototypes

/**
 * Parses command-line arguments and populates the trace_options structure.
 *
 * @param argc Number of command-line arguments.
 * @param argv Array of command-line argument strings.
 * @param options Pointer to the trace_options structure to populate.
 */
void trace_parse_arguments(int argc, char *argv[], struct trace_options *options);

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
unsigned short trace_calculate_checksum(unsigned short *addr, int len);

/**
 * Calculates the time difference in milliseconds between two timeval structures.
 *
 * @param t1 Pointer to the start time.
 * @param t2 Pointer to the end time.
 * @return The time difference in milliseconds.
 */
double trace_get_time_ms(struct timeval *t1, struct timeval *t2);

/**
 * Sends an ICMP probe packet to the destination address with the specified TTL.
 *
 * @param sockfd Socket file descriptor.
 * @param dest_addr Pointer to the destination address structure.
 * @param ttl Time-to-live value for the packet.
 * @param seq Sequence number for the probe packet.
 * @return Number of bytes sent on success, or -1 on failure.
 */
int trace_send_probe(int sockfd, const struct sockaddr_in *dest_addr, int ttl, int seq);

/**
 * Receives an ICMP reply for a previously sent probe packet.
 *
 * @param sockfd Socket file descriptor.
 * @param ttl Time-to-live value of the probe.
 * @param rtt Pointer to store the calculated round-trip time.
 * @param ip_str Pointer to store the string representation of the sender's IP address.
 * @return 0 on success, or -1 on failure (e.g., timeout or unexpected reply).
 */
int trace_receive_probe(int sockfd, double *rtt, char *ip_str);
int run_traceroute(int argc, char *argv[]);
#endif // TRACEROUTE_H