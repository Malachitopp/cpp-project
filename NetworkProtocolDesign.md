# Header 
1) sequence number 
2) timestamp 
3) Message type 
4) Version number 


# Body 
1) Bitmask 
2) How do you send certain data types 


Layout 
must become big endian for the network order 
padding must be dealt with
UDP datagrams have a no fragmentation limit of 1472 bytes  


Opportunistic batching - queued messages get batched into a body, single ones get sent immediately 

32 bit sequence would wrap around in hours - days 
64 bit doesnt have wrapping issues and makes the code easier 

Latency analysis would prevent a timestamp counter variable so 64 bit used again. 


HEADER 
offset   size (bytes)   type      field
0        8              uint64    sequence number 
8        8              uint64    timestamp 
16       1              uint8     message type 
17       1              uint8     version 
total: 18 bytes
*all unsigned since they dont need to be negative 


BODY 
offset   size (bytes)   type      field 
0        4              uint32    icao header 
4        2              uint16    presence bitmask 
6        4              int32     altitude  (can be negative) 
10       2              uint16    ground speed 
12       2              uint16    track degree
14       4              int32     lat deg (degrees x 10^7)
18       4              int32     long deg (degrees x 10^7)
22       2              int16     vertical rate 
24       8              char[8]   callsign (padded with spaces)
32       2              uint16    squark 
34       1              uint8     flag 
total: 35 bytes

Whole packet: 18 + 35 = 53 bytes
