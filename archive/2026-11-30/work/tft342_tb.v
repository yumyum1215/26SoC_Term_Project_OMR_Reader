`timescale 1ns/1ps
module IOBUF(input I,T,output O,inout IO);
    assign IO=T ? 1'bz : I;
    assign O=IO;
endmodule
module camera_i2c(input clk,SW_1,scl_in,sda_in,output camera_RESETn,camera_PWDN,scl_release,sda_release,init_done,init_nack);
endmodule
module tft341_tb;
    reg clk=0, resetn=0;
    reg [31:0] command=0;
    wire pclk,de,hs,vs;
    wire [15:0] data;
    wire [31:0] status;
    omr_video dut(.clk(clk),.resetn(resetn),.camera_PCLK(1'b0),
        .camera_VSYNC(1'b0),.camera_HSYNC(1'b0),.camera_data(8'b0),.servo_pwm_monitor(1'b0),
        .command(command),.panel_digits(32'hffffffff),.TFTLCD_D(data),
        .TFTLCD_TCLK(pclk),.TFTLCD_DE_out(de),.TFTLCD_Hsync(hs),.TFTLCD_Vsync(vs),.status(status));
    always #10 clk=~clk;
    time last_rise=0,last_fall=0;
    integer x=0,y=0,frame=0,pixels=0,act=0,row=0,errors=0,i;
    reg [15:0] expected;
    reg visible,badge_rect,guide;
    task error;
        input [8*50-1:0] msg;
        begin
            if(errors<6) $display("ERROR frame=%0d x=%0d y=%0d %s",frame,x,y,msg);
            errors=errors+1;
        end
    endtask
    always @(negedge pclk) if (resetn && last_rise) begin
        if ($time-last_rise!=40) error("clock high width");
        last_fall=$time;
    end
    always @(posedge pclk) if(resetn) begin
        if(last_rise && $time-last_rise!=100) error("pixel period");
        if(last_fall && $time-last_fall!=60) error("clock low width");
        last_rise=$time;
        visible=x>=42 && x<522 && y>=12 && y<284;
        if(de!==1'b1 || hs!==(x>=40 && x<522) || vs!==(y>=10 && y<284)) error("DE or sync");
        if(!visible && data!==0) error("non-black blanking");
        badge_rect=(521-x)>=438 && (521-x)<470 && (283-y)>=4 && (283-y)<36;
        if(visible && (frame==1 || frame==2 || frame==3)) begin
            expected=frame==3 ? 16'h559f : 16'hffff;
            if(!badge_rect && data!==expected) error("mixed or incomplete dashboard page");
            if(521-x==454 && 283-y==5 && data!==16'h2251) error("countdown background");
        end
        if(frame>0 && (dut.shown_view!==((frame==4)?0:6) ||
             dut.shown_seconds!==((frame==4)?0:(frame==3)?9:10))) error("mid-frame view or timer change");
        if(visible) begin act=act+1; row=row+1; end
        pixels=pixels+1;
        if(x==522) begin
            if(row!=((y>=12 && y<284)?480:0)) error("active row width");
            row=0; x=0;
            if(y==284) begin
                if(act!=480*272 || pixels!=523*285) error("frame length");
                $display("FRAME %0d clocks=%0d active=%0d",frame,pixels,act);
                pixels=0;act=0;y=0;frame=frame+1;
                if(frame==5) begin
                    if(errors) $display("FAIL %0d",errors);
                    else $display("PASS 5 frames, clock widths, continuous panel enable, page flip and timer");
                    $finish;
                end
            end else y=y+1;
        end else x=x+1;
    end
    task upload_span;
        input integer first,last,page;
        input [7:0] fill;
        begin
            for(i=first;i<last;i=i+1) begin
                @(negedge clk);
                command=32'h0e000000 | (page<<29) | (i<<8) | fill;
            end
        end
    endtask
    initial begin
        repeat(8) @(negedge clk);
        resetn=1;
        upload_span(0,65280,1,8'h33);
        @(negedge clk); command=32'h36a00000;
        wait(frame==1 && y==265);
        if(status[0]!==1) error("first page ACK");
        upload_span(0,65280,0,8'h55);
        wait(frame==2 && y>1);
        @(negedge clk); command=32'h16900000;
        wait(frame==3 && y==10);
        if(status[0]!==0) error("second page ACK");
        @(negedge clk); command=32'h80000000;
        force dut.cpu_pixel=16'ha5a5;
        #1; if(status[15:0]!==16'ha5a5) error("captured RGB565 bit 0");
        release dut.cpu_pixel;
        @(negedge clk); command=0;
    end
endmodule
