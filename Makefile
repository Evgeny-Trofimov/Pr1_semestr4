CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -O2

.PHONY: all clean test
all: server client

server: main.cpp server.cpp business.cpp dataaccess.cpp server.h business.h dataaccess.h models.h protocol.h
	$(CXX) $(CXXFLAGS) main.cpp server.cpp business.cpp dataaccess.cpp -o server -lcrypto

client: client.cpp protocol.h
	$(CXX) $(CXXFLAGS) client.cpp -o client

clean:
	rm -f server client
