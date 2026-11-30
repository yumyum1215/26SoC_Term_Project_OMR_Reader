`timescale 1ns/1ps
module IOBUF(input I,T, inout IO, output O);
assign IO=T?1'bz:I; assign O=IO;
endmodule
module camera_i2c(input clk,SW_1,scl_in,sda_in,output camera_RESETn,camera_PWDN,scl_release,sda_release,init_done,init_nack);
assign {camera_RESETn,camera_PWDN,scl_release,sda_release,init_done,init_nack}=6'b101110;
endmodule
module guide32_tb;
reg clk=0,pclk=0,resetn=0,href=0,vs=1,servo=0;
reg [7:0] data=0;wire [31:0] status;
always #10 clk=~clk;
always #2 pclk=~pclk;
omr_video dut(.clk(clk),.resetn(resetn),.servo_pwm_monitor(servo),.command(32'd0),.panel_digits(32'd0),
 .status(status),.camera_PCLK(pclk),.camera_HSYNC(href),.camera_VSYNC(vs),.camera_data(data));
task check_frame(input bright_inside,input bright_outside);
integer y,x;reg [7:0] p;
begin
    @(negedge pclk);vs=0;
    for (y=0;y<272;y=y+1) begin
        for (x=0;x<480;x=x+1) begin
            p=(x>=24 && x<=455 && y>=32 && y<=239 ? bright_inside : bright_outside)?8'hff:8'h00;
            href=1;data=p;@(negedge pclk);data=p;@(negedge pclk);
        end
        href=0;@(negedge pclk);
    end
    vs=1;repeat(4) @(negedge pclk);
    if (dut.frame_aligned!==bright_inside || dut.frame[0]!==0 ||
        dut.frame[32*480+23]!==0 || dut.frame[32*480+456]!==0 ||
        dut.frame[31*480+200]!==0 || dut.frame[240*480+200]!==0 ||
        dut.frame[32*480+24] !== (bright_inside ? 16'hffff : 16'h0000) ||
        dut.frame[239*480+455] !== (bright_inside ? 16'hffff : 16'h0000))
        $fatal(1,"mask/alignment failure");
end
endtask
initial begin
    repeat(4) @(negedge clk);resetn=1;repeat(6) @(negedge pclk);
    check_frame(0,1);check_frame(1,1);check_frame(1,0);
    @(negedge clk);servo=1;repeat(27200) @(negedge clk);servo=0;
    repeat(2) @(negedge clk);
    if (status[31:21]!==272) $fatal(1,"544 us");
    servo=1;repeat(120000) @(negedge clk);servo=0;repeat(2) @(negedge clk);
    if (status[31:21]!==1200) $fatal(1,"2400 us");
    $display("PASS guide mask, alignment independent of exterior, PWM widths");$finish;
end
endmodule
