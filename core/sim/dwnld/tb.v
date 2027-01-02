`timescale 1ns/1ps
// ROM download circuit of jtframe: mode 0 through the DDR, 1 the same with a data word that arrives while the port says busy, 2 byte by byte
`ifdef OLD
`define FAILED 0
`else
`define FAILED u.ddr_fail
`endif
module tb; parameter MODE=0, LEN=5000;
reg clk=0, rst=1; always #5.2 clk=~clk;
reg hd=0, hw=0; reg [7:0] idx=0, hdat=0; reg [26:0] ha=0; wire hwait, irom, iwr; wire [26:0] ia; wire [7:0] id;
reg busy=0, rdy=0; reg [63:0] dout=0; wire [7:0] bc; wire [28:0] da; wire rd;
jtframe_mister_dwnld u(.rst(rst),.clk(clk),.dwnld_busy(irom),.prog_we(1'b0),.prog_rdy(1'b1),.hps_download(hd),.hps_upload(1'b0),.hps_index(idx),.hps_wr(hw),.hps_addr(ha),.hps_dout(hdat),.hps_wait(hwait),
 .ioctl_rom(irom),.ioctl_wr(iwr),.ioctl_addr(ia),.ioctl_dout(id),.status(0),.ddram_busy(busy),.ddram_burstcnt(bc),.ddram_addr(da),.ddram_dout(dout),.ddram_dout_ready(rdy),.ddram_rd(rd));
function [7:0] b(input integer a); b=a*7+(a>>8)*13+1; endfunction
integer sd=7; integer left=0,lat=0,pos=0,k,got=0,bad=0,nb=0;
always @(posedge clk) begin rdy<=0; busy<=(MODE==5) && ($random(sd)&3)==0;
  if(rd && !busy && left==0) begin left<=bc; lat<=20; pos<=(da-29'h6000000)*8; end
  else if(lat!=0) lat<=lat-1;
  else if(left!=0) begin rdy<=1; for(k=0;k<8;k=k+1) dout[k*8+:8]<=b(pos+k); pos<=pos+8; left<=left-1; nb<=nb+1; if(MODE==1 && nb==300) busy<=1; if(MODE==3 && nb==300) rdy<=0; if(MODE==4 && nb>=300) rdy<=0; if(MODE==5 && ($random(sd)&3)==0) begin rdy<=0; pos<=pos; left<=left; end end
  if(iwr && irom) begin got<=got+1; if(id!==b(ia)) bad<=bad+1; end end
integer i;
initial begin repeat(20) @(posedge clk); rst<=0; repeat(20) @(posedge clk); hd<=1; repeat(5) @(posedge clk);
  if(MODE==2) for(i=0;i<LEN;i=i+1) begin ha<=i; hdat<=b(i); hw<=1; @(posedge clk); hw<=0; repeat(14) @(posedge clk); end else begin ha<=LEN; repeat(50) @(posedge clk); end
  hd<=0; repeat(5) @(posedge clk);
  for(i=0;i<12000000 && hwait;i=i+1) @(posedge clk);
  $display("mode %0d: fail %0d, bytes %0d of %0d, wrong %0d, %s", MODE, `FAILED, got, LEN, bad, hwait?"STUCK: the MiSTer waits for ever":irom?"ended, game in reset":"finished"); $finish; end
endmodule
