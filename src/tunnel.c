#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "tunnel.h" // Function prototypes

unsigned short tunnel_calculate_checksum(unsigned short *addr, int len) {
    int nleft = len;           // Number of bytes left to process
    int sum = 0;               // Accumulator for the checksum
    unsigned short *w = addr;  // Pointer to the data buffer
    unsigned short answer = 0; // Final checksum

    // Sum 16-bit words
    while (nleft > 1) {
        sum += *w++;
        nleft -= 2;
    }

    // Handle the remaining byte, if present
    if (nleft == 1) {
        *(unsigned char *)(&answer) = *(unsigned char *)w; // Treat remaining byte as 16 bits
        sum += answer;
    }

    // Fold 32-bit sum into 16 bits and take the one's complement
    sum = (sum >> 16) + (sum & 0xFFFF); // Fold high-order bits
    sum += (sum >> 16);                // Add carry bits
    answer = ~sum;                     // Take one's complement
    return answer;
}

int tunnel_send_icmp_data(int sockfd, struct sockaddr_in *dest_addr, char *data, size_t length) {
    struct tunnel_icmp_packet packet; // Define the custom ICMP packet struct
    memset(&packet, 0, sizeof(packet)); // Clear the packet memory (zero out)

    // Set up the ICMP header
    packet.hdr.type = ICMP_ECHO;      // Echo Request type
    packet.hdr.code = 0;              // Code 0 for Echo Request
    packet.hdr.un.echo.id = getpid(); // Use the process ID as the identifier
    static int sequence = 0;          // Static variable to track the sequence number
    packet.hdr.un.echo.sequence = sequence++; // Increment the sequence number for each packet

    // Copy the provided data into the payload
    size_t payload_size = length > PAYLOAD_SIZE ? PAYLOAD_SIZE : length; // Ensure data fits within the payload
    memcpy(packet.payload, data, payload_size); // Copy data to payload

    // Calculate the checksum for the ICMP header and payload
    packet.hdr.checksum = 0; // Initialize checksum to 0 before calculation
    packet.hdr.checksum = tunnel_calculate_checksum((unsigned short *)&packet,
                                             sizeof(struct icmphdr) + payload_size);



    // Send the packet using the raw socket
    return sendto(sockfd, &packet, sizeof(struct icmphdr) + payload_size, 0,
                  (struct sockaddr *)dest_addr, sizeof(*dest_addr));
}

/*
 * This program reads data from a file and sends it in chunks as ICMP Echo Request
 * packets to a specified destination.
 */
int run_tunnel(void) {
    // Create a raw socket for sending ICMP packets
    int sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (sockfd < 0) {
        perror("Socket creation failed");
        exit(1); // Exit with error if socket creation fails
    }

    // Set up the destination address
    struct sockaddr_in dest_addr;              // Structure to hold the destination address
    memset(&dest_addr, 0, sizeof(dest_addr));  // Zero out the structure
    dest_addr.sin_family = AF_INET;           // Set to IPv4
    if (inet_pton(AF_INET, TARGET_IP, &dest_addr.sin_addr) <= 0) {
        perror("Invalid destination IP address");
        exit(1); // Exit with error if IP address conversion fails
    }

    // Open the target file for reading
    int fd = open(TARGET_FILE, O_RDONLY); // Open the file in read-only mode
    if (fd < 0) {
        perror("File open failed");
        exit(1); // Exit with error if file cannot be opened
    }

    // Buffer to hold chunks of the file data
    char buffer[PAYLOAD_SIZE];
    ssize_t bytes_read;

    // Read the file and send its contents as ICMP packets
    while ((bytes_read = read(fd, buffer, PAYLOAD_SIZE)) > 0) {
        // Send the read data as an ICMP packet
        if (tunnel_send_icmp_data(sockfd, &dest_addr, buffer, bytes_read) < 0) {
            perror("Failed to send ICMP packet");
        }
        usleep(100000); // Small delay (100ms) between packets to avoid flooding
    }

    // Close the file descriptor and socket before exiting
    close(fd);
    close(sockfd);
    return 0; // Return success
}

#ifdef STANDALONE
int main(void) {
    return run_tunnel();
}
#endif