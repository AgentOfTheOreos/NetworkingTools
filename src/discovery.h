#ifndef DISCOVERY_H
#define DISCOVERY_H

#include <arpa/inet.h>       // Definitions for Internet Operations: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/arpa_inet.h.html
#include <sys/socket.h>      // Socket Interfaces: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_socket.h.html
#include <netinet/ip_icmp.h> // ICMP Header Definitions: https://man7.org/linux/man-pages/man7/icmp.7.html
#include <netinet/in.h>      // Internet Address Family: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/netinet_in.h.html
#include <errno.h>           // Error Codes: https://en.cppreference.com/w/c/error/errno
#include <sys/time.h>        // Time Types: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_time.h.html
#include <poll.h>            // Polling for Events: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/poll.h.html

#define DISC_PING_PKT_SIZE 64
#define DISC_RECV_TIMEOUT 100  // 100ms timeout per host

// Struct for command line options
struct discovery_scan_options {
    char *ip_address;
    int subnet_mask;
};

// Struct for ICMP packet
struct discovery_ping_pkt {
    struct icmphdr hdr;
    char msg[DISC_PING_PKT_SIZE - sizeof(struct icmphdr)];
};

// Function prototypes
/**
 * parse_arguments - Parses command-line arguments for the program.
 *
 * @argc: The number of command-line arguments passed to the program.
 * @argv: An array of command-line argument strings.
 * @options: Pointer to a struct scan_options where parsed options will be stored.
 *
 * This function processes the command-line arguments passed to the program. It
 * expects two options:
 * - `-a <ip>`: The IP address to scan (required).
 * - `-c <subnet_mask>`: The subnet mask to define the scan range (required).
 *
 * If invalid arguments are provided, or if required arguments are missing,
 * the function prints an error message and exits the program.
 */
void discovery_parse_arguments(int argc, char *argv[], struct discovery_scan_options *options);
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
unsigned short discovery_calculate_checksum(unsigned short *addr, int len);
/**
 * send_ping - Sends an ICMP Echo Request (ping) packet.
 *
 * @sockfd: The raw socket descriptor used to send the packet.
 * @dest_addr: Pointer to a sockaddr_in structure specifying the destination address.
 *
 * Returns:
 * - On success: The number of bytes sent.
 * - On failure: -1 if sending fails.
 *
 * This function constructs an ICMP Echo Request packet, including the ICMP header
 * and payload. It calculates the checksum for the packet and sends it to the
 * specified destination address using the raw socket. This function is typically
 * used for host reachability checks.
 */
int discovery_send_ping(int sockfd, struct sockaddr_in *dest_addr);
/**
 * is_host_active - Checks if a host is active by sending an ICMP Echo Request.
 *
 * @sockfd: The raw socket descriptor used for sending and receiving packets.
 * @ip_addr: The IP address of the host to check (as a string).
 *
 * Returns:
 * - 1 if the host is active (a valid ICMP Echo Reply is received).
 * - 0 if the host is inactive (timeout or no response).
 *
 * This function sends an ICMP Echo Request (ping) to the specified IP address
 * and waits for a response within a predefined timeout period. If a valid
 * ICMP Echo Reply or other expected response is received, the host is considered
 * active.
 */
int discovery_is_host_active(int sockfd, const char *ip_addr);
int run_discovery(int argc, char *argv[]);
#endif //DISCOVERY_H
