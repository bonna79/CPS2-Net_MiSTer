localparam N96=202, N48=94; // 32-bit words in each chain
localparam [31:0] MAPID = 32'h8b749991; // CRC-32 of the list of registers and memories: a state only fits the netlist that wrote it
// group 0: depth 2^15
// group 1: depth 2^11
// group 2: depth 2^11
// group 3: depth 2^10
// group 4: depth 2^8
// group 5: depth 2^7
// group 6: depth 2^8
// group 7: depth 2^13
localparam [31:0] LOGD = {4'd13,4'd8,4'd7,4'd8,4'd10,4'd11,4'd11,4'd15}; // log2 of the depth of each group
