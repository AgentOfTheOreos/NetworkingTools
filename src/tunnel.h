#ifndef TUNNEL_H
#define TUNNEL_H

#include <sys/socket.h>      // Socket Interfaces: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_socket.h.html
#include <netinet/ip.h>      // IP Header Definitions: https://man7.org/linux/man-pages/man7/ip.7.html
#include <netinet/ip_icmp.h> // ICMP Header Definitions: https://man7.org/linux/man-pages/man7/icmp.7.html
#include <arpa/inet.h>       // Definitions for Internet Operations: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/arpa_inet.h.html
#include <sys/types.h>       // Data Types: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/sys_types.h.html
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>           // Error Codes: https://en.cppreference.com/w/c/error/errno

#define TUNNEL_PACKET_SIZE 1024
#define PAYLOAD_SIZE (TUNNEL_PACKET_SIZE - sizeof(struct icmphdr))
#define TARGET_IP "1.2.3.4"
#define TARGET_FILE "/etc/hostname"

// Struct for ICMP packet
struct tunnel_icmp_packet {
    struct icmphdr hdr;
    char payload[PAYLOAD_SIZE];
};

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
unsigned short tunnel_calculate_checksum(unsigned short *addr, int len);

/**
 * send_icmp_data - Sends a custom ICMP Echo Request with a payload.
 *
 * @sockfd: Raw socket descriptor.
 * @dest_addr: Pointer to the destination address structure.
 * @data: Pointer to the data to send.
 * @length: Length of the data to send.
 *
 * Returns:
 * The number of bytes sent, or -1 on failure.
 *
 * This function constructs an ICMP Echo Request packet, including the header and
 * payload, calculates the checksum, and sends the packet using a raw socket.
 */
int tunnel_send_icmp_data(int sockfd, struct sockaddr_in *dest_addr, char *data, size_t length);
int run_tunnel(void);

#endif //TUNNEL_H