`timescale 1ns/1ps
// reset of the machine at random moments while ss_vid stores the picture: is a write burst left open in the DDR3 port?
module tb; parameter BUSY=10, N=250;
reg clk=0; always #5.2 clk=~clk; integer sd=11;
// raster of a core
reg [3:0] d=0; reg [8:0] h=0,v=0; wire cen=d==0; always @(posedge clk) begin d<=d==11?0:d+1; if(cen) begin h<=h+1; if(h==511) v<=v==261?0:v+1; end end
wire lh=h>=94&&h<478, lv=v>=26&&v<250;
wire req,gnt,vb,vr,rd,we; wire [7:0] bc; wire [28:0] ad; wire [63:0] di;
reg net=0, rst=1;
ss_vid u(.clk(clk),.net(net),.off(1'b0),.core_cen(cen),.core_cap(cen),.lhbl(lh),.lvbl(lv),.hs(h<38),.vs(v<4),.rgb({h,v,6'd0}),.req(req),.gnt(gnt),.busy(vb),.ready(vr),.burstcnt(bc),.addr(ad),.dout(64'd0),.rd(rd),.we(we),.din(di));
wire sw,srd,swe,srv; wire [7:0] sbc,sbe; wire [28:0] sad; wire [63:0] sdi;
ss_ddrarb a(.clk(clk),.DDRAM_BUSY(sw),.DDRAM_DOUT_READY(srv),.DDRAM_BURSTCNT(sbc),.DDRAM_BE(sbe),.DDRAM_ADDR(sad),.DDRAM_RD(srd),.DDRAM_WE(swe),.DDRAM_DIN(sdi),
 .fr_burstcnt(8'd1),.fr_be(8'd0),.fr_addr(29'd0),.fr_rd(1'b0),.fr_we(1'b0),.fr_din(64'd0),.en_req(1'b0),.en_burstcnt(8'd1),.en_addr(29'd0),.en_rd(1'b0),.en_we(1'b0),.en_din(64'd0),
 .vi_req(req),.vi_gnt(gnt),.vi_busy(vb),.vi_ready(vr),.vi_burstcnt(bc),.vi_addr(ad),.vi_rd(rd),.vi_we(we),.vi_din(di));
reg w=0, rv=0; wire mrd,mwe; wire [7:0] mbc,mbe; wire [28:0] mad; wire [63:0] mdi;
f2sdram_safe_terminator #(64,8) t(.clk(clk),.rst_req_sync(rst),.waitrequest_master(w),.burstcount_master(mbc),.address_master(mad),.readdata_master(64'd0),.readdatavalid_master(rv),.read_master(mrd),.writedata_master(mdi),.byteenable_master(mbe),.write_master(mwe),
 .waitrequest_slave(sw),.burstcount_slave(sbc),.address_slave(sad),.readdatavalid_slave(srv),.read_slave(srd),.writedata_slave(sdi),.byteenable_slave(sbe),.write_slave(swe));
integer wl=0, rl=0, lat=0, open=0, held=0, drop=0, i, k, nw=0, inb=0; reg hrd=0,hwe=0;
always @(posedge clk) begin
  if(hrd && !mrd || hwe && wl==0 && !mwe) drop=drop+1; hrd<=mrd&&w; hwe<=mwe&&w;
  if(mwe&&!w) begin wl=wl!=0?wl-1:mbc-1; nw=nw+1; end
  if(mrd&&!w) begin rl=rl+mbc; lat=20; end
  rv<=0; if(lat!=0) lat=lat-1; else if(rl!=0) begin rv<=1; rl=rl-1; end
  w<=($random(sd)&255)<BUSY; end
initial begin repeat(20) @(posedge clk); rst<=0; net<=`NET; wait(v==26); wait(v==30);
 for(i=0;i<N;i=i+1) begin
  k=($random(sd)&16'hfff)+6000; repeat(k) @(posedge clk); while(v<30||v>240) @(posedge clk);
  rst<=1; @(posedge clk); if(wl!=0) inb=inb+1; repeat(1500) @(posedge clk); if(wl!=0) begin open=open+1; wl=0; end rst<=0; end
 $display("net %0d, busy %0d%%: %0d resets, %0d inside a write burst, port left with an open burst %0d times, commands dropped while waiting %0d, words %0d",`NET,BUSY*100/256,N,inb,open,drop,nw); $finish; end
endmodule
