#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>

/*
 * auction_server.c
 * Single-threaded auction server using select() for I/O multiplexing.
 * Simultaneously monitors: listening socket (new connections),
 * all client sockets (bids/chat), and stdin (auctioneer commands).
 */

#define LEN 100
#define MSG_LEN 512
#define MAX_CLIENTS 10
#define MAX_ITEMS 20
#define max(a, b) (((a) > (b)) ? (a) : (b))

typedef struct
{
    char name[LEN];
    int highest_bid;
    int highest_bidder;
    int is_sold;
} item;

char name[MAX_CLIENTS][LEN] = {0};
int name_registered[MAX_CLIENTS] = {0};
item items[MAX_ITEMS];
int sockfds[MAX_CLIENTS];
int num_client = 0;
int num_item = 0;

void init(int item_id, int price, char *name, int len)
{
    memset(items[item_id].name, 0, sizeof(items[item_id].name));
    strncpy(items[item_id].name, name, len);
    items[item_id].highest_bid = price;
    items[item_id].highest_bidder = -1;
    items[item_id].is_sold = 0;
}

void shutdown_handler(int sig)
{
    (void)sig; // otherwise compiler will give a warning
    char msg[] = "QUIT\n";
    for (int i = 1; i < num_client; i++)
    {
        send(sockfds[i], msg, strlen(msg), 0);
        close(sockfds[i]);
    }
    close(sockfds[0]);
    printf("Server shut down gracefully.\n");
    exit(0);
}

void broadcast(char *message, int clients[], int num_clients, int sender, int skip_sender)
{
    for (int i = 1; i < num_clients; i++)
    {
        if (!(skip_sender && i == sender))
        {
            // snprintf always adds '\0'
            char to_send[MSG_LEN] = {0};
            // skip_sender == 2: general chat, prepend "<username>: "
            if (skip_sender == 2)
                snprintf(to_send, sizeof(to_send) - 1, "%s: %s\n", name[sender], message);
            else
                snprintf(to_send, sizeof(to_send) - 1, "%s", message);
            int bytes_sent = send(clients[i], to_send, strlen(to_send), 0);
            if (bytes_sent <= 0)
            {
                perror("server: send error");
            }
            else
            {
                // printf("%d bytes sent successfully!\n", is_send);
            }
        }
    }
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        exit(1);
    }

    // Step 1: Socket
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("server: socket");
        exit(1);
    }

    // Step 2: Bind
    // set the struct
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[1]));
    addr.sin_addr.s_addr = INADDR_ANY;
    memset(addr.sin_zero, 0, sizeof(addr.sin_zero));

    int is_bind = bind(sockfd, (struct sockaddr *)&addr, sizeof(addr));

    if (is_bind < 0)
    {
        perror("server: bind");
        exit(1);
    }

    // Step 3: listen
    if (listen(sockfd, 10) < 0)
    {
        perror("server: listen");
        exit(1);
    }

    printf("Auction server started on port %s. Waiting for bidders...\n", argv[1]);

    // Register signal handlers
    signal(SIGINT, shutdown_handler);
    signal(SIGTERM, shutdown_handler);

    sockfds[0] = sockfd;
    num_client = 1;

    // Per-client persistent message buffers (index matches sockfds[])
    char client_buffers[MAX_CLIENTS][LEN];
    memset(client_buffers, 0, sizeof(client_buffers));

    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(0, &fds);
    FD_SET(sockfd, &fds);
    int nfds = sockfd + 1;

    // LOOK FOR NEW CLIENTS (CHECK IF SOME MOVEMENT HAPPENS IN THE LSITENING SOCKET)
    while (1)
    {
        // select changes the readfds so  we keep copy of it
        fd_set readfds = fds;
        int nsuccess = select(nfds, &readfds, NULL, NULL, NULL);
        if (nsuccess < 0)
        {
            perror("server: select");
            exit(1);
        }

        // check  for first socket in fds
        if (FD_ISSET(sockfds[0], &readfds))
        {
            struct sockaddr_in cliaddr;
            memset(&cliaddr, 0, sizeof(cliaddr));
            socklen_t len = sizeof(cliaddr);
            int is_accept = accept(sockfd, (struct sockaddr *)&cliaddr, &len);

            if (is_accept < 0)
            {
                perror("server: accept");
                exit(1);
            }
            if (num_client >= MAX_CLIENTS)
            {
                close(is_accept);
            }
            else
            {
                sockfds[num_client] = is_accept;
                memset(client_buffers[num_client], 0, LEN);
                num_client++;
                FD_SET(is_accept, &fds);
                nfds = max(nfds, is_accept + 1);
                //printf("New Client Accepted at fd %d.\n", is_accept);
            }
        }

        //It will be readfs not fds
        if (FD_ISSET(0, &readfds))
        {
            char command[MSG_LEN] = {0};
            fgets(command, sizeof(command) - 1, stdin);
            if (!strncmp(command, "/item", 5))
            {
                char *tok = strtok(command, " ");
                char item_name[LEN] = {0};
                int price = 0;
                int i = 0;
                while (tok != NULL)
                {
                    if (i == 1)
                    {
                        strcpy(item_name, tok);
                    }
                    else if (i == 2)
                    {
                        price = atoi(tok);
                    }
                    i++;
                    //printf("Token %d -> %s\n", i, tok);
                    tok = strtok(NULL, " ");
                }
                init(num_item++, price, item_name, strlen(item_name));
                char message[MSG_LEN] = {0};
                snprintf(message, sizeof(message), "[AUCTION] Now bidding on: %s | Starting price: $%d\n", item_name, price);
                printf("%s", message);
                broadcast(message, sockfds, num_client, 0, 0);
            }
            else if (!strncmp(command, "/close", 6))
            {
                if (num_item == 0)
                {
                    printf("[SERVER] No active item to close.\n");
                    continue;
                }
                items[num_item - 1].is_sold = 1;
                char message[MSG_LEN] = {0};
                if (items[num_item - 1].highest_bidder == -1)
                {
                    snprintf(message, sizeof(message), "[AUCTION] No bids received. %s is unsold.\n", items[num_item - 1].name);
                }
                else
                {
                    snprintf(message, sizeof(message), "[AUCTION] SOLD! %s goes to %s for $%d\n", items[num_item - 1].name, name[items[num_item - 1].highest_bidder], items[num_item - 1].highest_bid);
                }
                printf("%s", message);
                broadcast(message, sockfds, num_client, 0, 0);
            }
            else if (!strncmp(command, "/quit", 5))
            {
                char message[MSG_LEN] = {0};
                snprintf(message, sizeof(message), "[SERVER] Auction has ended. Goodbye!\n");
                broadcast(message, sockfds, num_client, 0, 0);
                raise(SIGINT);
            }
        }

        // check for all other sockets in fds
        for (int i = 1; i < num_client; i++)
        {
            if (FD_ISSET(sockfds[i], &readfds))
            {
                char temp[LEN] = {0};

                int is_recv = recv(sockfds[i], temp, sizeof(temp) - 1, 0);
                if (is_recv > 0)
                {
                    temp[is_recv] = '\0';
                    strncat(client_buffers[i], temp, LEN - strlen(client_buffers[i]) - 1);
                    char *pos;
                    while ((pos = strchr(client_buffers[i], '\n')) != NULL)
                    {
                        *pos = '\0';
                        if (!strncmp(client_buffers[i], "/bid", 4))
                        {
                            // Parse bid amount from "/bid <amount>"
                            char value[LEN] = {0};
                            int j = 0;
                            while(client_buffers[i][j + 5] <= '9' && client_buffers[i][j + 5] >= '0'){
                                value[j] = client_buffers[i][j + 5];
                                j++;
                            }
                            value[j] = '\0';
                            int bid_amount = atoi(value);
                            char message[MSG_LEN] = {0};
                            if (num_item == 0 || items[num_item - 1].is_sold == 1)
                            {
                                snprintf(message, sizeof(message), "[SERVER] No active auction. Please wait for the next item.\n");
                                send(sockfds[i], message, strlen(message), 0);
                            }
                            else if (items[num_item - 1].highest_bid >= bid_amount)
                            {
                                snprintf(message, sizeof(message), "[SERVER] Your bid of $%d is too low. Current highest bid is $%d\n", bid_amount, items[num_item - 1].highest_bid);

                                send(sockfds[i], message, strlen(message), 0);
                            }
                            else
                            {
                                items[num_item - 1].highest_bid = bid_amount;
                                items[num_item - 1].highest_bidder = i;
                                snprintf(message, sizeof(message), "[BID] %s bids $%d on %s\n", name[i], bid_amount, items[num_item - 1].name);
                                broadcast(message, sockfds, num_client, 0, 0);
                            }
                            memmove(client_buffers[i], pos + 1, strlen(pos + 1) + 1);
                        }
                        else if (!strncmp(client_buffers[i], "QUIT", 4))
                        {
                            printf("Client at fd %d quitted\n", sockfds[i]);
                            FD_CLR(sockfds[i], &fds);
                            close(sockfds[i]);
                            sockfds[i] = sockfds[num_client - 1];
                            strcpy(name[i], name[num_client - 1]);
                            name_registered[i] = name_registered[num_client - 1];
                            memcpy(client_buffers[i], client_buffers[num_client - 1], LEN);
                            num_client--;
                            i--;
                        }
                        else if (!strncmp(client_buffers[i], "NAME", 4))
                        {
                            name_registered[i] = 1;
                            strcpy(name[i], client_buffers[i] + 5);
                            char message[MSG_LEN] = {0};
                            snprintf(message, sizeof(message), "[SERVER] %s has entered the auction room.\n", name[i]);
                            printf("%s", message);
                            broadcast(message, sockfds, num_client, i, 1);
                            memmove(client_buffers[i], pos + 1, strlen(pos + 1) + 1);
                        }
                        else
                        {
                            broadcast(client_buffers[i], sockfds, num_client, i, 2);
                            memmove(client_buffers[i], pos + 1, strlen(pos + 1) + 1);
                        }
                    }
                }
                else if (is_recv == 0)
                {
                    char message[MSG_LEN] = {0};
                    snprintf(message, sizeof(message), "[SERVER] %s has left the auction room.\n", name[i]);
                    broadcast(message, sockfds, num_client, i, 1);
                    FD_CLR(sockfds[i], &fds);
                    close(sockfds[i]);
                    sockfds[i] = sockfds[num_client - 1];
                    strcpy(name[i], name[num_client - 1]);
                    name_registered[i] = name_registered[num_client - 1];
                    memcpy(client_buffers[i], client_buffers[num_client - 1], LEN);
                    num_client--;
                    i--;
                }
                else
                {
                    perror("recv");
                }
            }
        }
    }
}