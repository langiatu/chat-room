CC:=gcc

server:server.c
	- $(CC) -o $@ $^


client:client.c
	- $(CC) -o $@ $^