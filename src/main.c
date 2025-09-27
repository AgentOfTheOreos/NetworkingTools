#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ping.h"
#include "traceroute.h"
#include "discovery.h"
#include "tunnel.h"

void print_usage(void) {
    printf("\nNetwork Tools Menu:\n");
    printf("1. Ping Tool\n");
    printf("2. Traceroute Tool\n");
    printf("3. Network Discovery Tool\n");
    printf("4. ICMP Tunnel Tool\n");
    printf("5. Exit\n");
    printf("\nEnter your choice (1-5): ");
}

int main(void) {
    char input[100];
    char *tool_argv[32];  // Array to hold tool arguments
    int tool_argc;        // Argument count for tools

    while (1) {
        print_usage();
        fgets(input, sizeof(input), stdin);
        int choice = atoi(input);

        // Get tool-specific arguments
        printf("Enter arguments (or press Enter for none): ");
        fgets(input, sizeof(input), stdin);
        input[strcspn(input, "\n")] = 0;  // Remove newline

        // Parse input into argc/argv format
        tool_argv[0] = "tool";  // Program name
        tool_argc = 1;

        // Use proper string tokenization
        if (strlen(input) > 0) {  // Only parse if there are arguments
            char *arg = strtok(input, " ");
            while (arg != NULL && tool_argc < 31) {
                tool_argv[tool_argc] = strdup(arg);  // Make a copy of the argument
                tool_argc++;
                arg = strtok(NULL, " ");
            }
        }

        switch (choice) {
            case 1:
                printf("\nRunning Ping Tool...\n");
            run_ping(tool_argc, tool_argv);
            break;
            case 2:
                printf("\nRunning Traceroute Tool...\n");
            run_traceroute(tool_argc, tool_argv);
            break;
            case 3:
                printf("\nRunning Network Discovery Tool...\n");
            run_discovery(tool_argc, tool_argv);
            break;
            case 4:
                printf("\nRunning ICMP Tunnel Tool...\n");
            run_tunnel();
            break;
            case 5:
                printf("\nExiting...\n");
            return 0;
            default:
                printf("\nInvalid choice. Please try again.\n");
        }

        // Free the argument strings
        for (int i = 1; i < tool_argc; i++) {
            free(tool_argv[i]);
        }
    }
    return 0;
}