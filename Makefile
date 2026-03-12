all:
	gcc -Wall -o server auction_server.c
	gcc -Wall -o client bidder_client.c

server1: server
	./server 8080

server2: server
	./server 8081

client1: client
	./client 127.0.0.1 8080

client2: client
	./client 127.0.0.1 8081

clean:
	rm -f server client

