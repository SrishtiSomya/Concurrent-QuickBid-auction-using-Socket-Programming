# QuickBid — CS39006 Assignment 5

## Compile
```
make all
```

## Run

Start the server:
```
./server <port>
```

Start a client (in a separate terminal):
```
./client <IP> <port>
```

Example using the Makefile shortcuts:
```
make server1       # runs ./server 8080
make server1       # runs ./server 8081
make client1       # runs ./client 127.0.0.1 8080
make client2       # runs ./client 127.0.0.1 8081
```

## Server commands
- `/item <name> <starting_price>` — put an item up for auction
- `/close` — close bidding and announce the winner
- `/quit` — shut down the server

## Client commands
- `/bid <amount>` — place a bid
- Any other text — sent as a chat message to all other bidders
