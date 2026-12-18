src = device.cpp pugixml.cpp main.cpp
obj = device.o pugixml.o main.o netclient.o gb28181_header_maker.o h264_parser.o HexStringUtils.o LoadH264.o NaluProvider.o
target = app
CC = g++
CFLAGS = -O2 
CXXFLAGS = -O2 

app: main.o  pugixml.o netclient.o gb28181_header_maker.o h264_parser.o HexStringUtils.o LoadH264.o NaluProvider.o device.o
	g++ main.o device.o pugixml.o netclient.o gb28181_header_maker.o h264_parser.o HexStringUtils.o LoadH264.o NaluProvider.o -o app -L../lib -lyaml-cpp -leXosip2 -losip2 -losipparser2  -lpthread $(CXXFLAGS)



pugixml.o: pugixml.cpp
	g++ -c pugixml.cpp -o pugixml.o $(CXXFLAGS)

netclient.o: netclient.cpp
	g++ -c netclient.cpp -o netclient.o $(CXXFLAGS)

gb28181_header_maker.o: gb28181_header_maker.cpp
	g++ -c gb28181_header_maker.cpp -o gb28181_header_maker.o $(CXXFLAGS)

h264_parser.o: h264_parser.c
	gcc -c h264_parser.c -o h264_parser.o $(CFLAGS)

HexStringUtils.o: HexStringUtils.cpp
	g++ -c HexStringUtils.cpp -o HexStringUtils.o $(CXXFLAGS)

LoadH264.o: LoadH264.cpp
	g++ -c LoadH264.cpp -o LoadH264.o $(CXXFLAGS)

NaluProvider.o: NaluProvider.cpp
	g++ -c NaluProvider.cpp -o NaluProvider.o $(CXXFLAGS)

device.o: device.cpp
	g++ -c device.cpp -o device.o -I../include/ -lpthread $(CXXFLAGS)
main.o: main.cpp
	g++ -c main.cpp -o main.o -I../include $(CXXFLAGS)



.PHONY: clean
clean:
	rm -rf $(obj) $(target)
