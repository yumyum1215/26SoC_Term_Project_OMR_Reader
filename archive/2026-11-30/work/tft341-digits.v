`timescale 1ns/1ps
module IOBUF(input I,T,output O,inout IO);
    assign IO=T ? 1'bz : I;
    assign O=IO;
endmodule
module camera_i2c(input clk,SW_1,scl_in,sda_in,output camera_RESETn,camera_PWDN,scl_release,sda_release,init_done,init_nack);
endmodule
module ui34_tb;
    reg clk=0, rst=1;
    reg [31:0] cmd=0, digits=32'h01234567;
    wire [7:0] com,seg;
    wire [15:0] out;
    omr_panel p(.clk(clk),.resetn(rst),.digits(digits),.raw_buttons(4'hf),.segcom(com),.segdata(seg));
    omr_video v(.clk(clk),.resetn(rst),.command(cmd),.TFTLCD_D(out),.panel_digits(digits));
    reg [7:0] expected [0:10];
    reg [14:0] shapes [0:9];
    integer i,m,s,px,py,gx,gy,value,ix,iy,failures,checks;
    reg expect_ink;
    task frame_blank;
        begin
            force v.x=522; force v.y=284; force v.phase=4;
            #1; clk=1; #1; clk=0; force v.phase=1;
        end
    endtask
    initial begin
        expected[0]=8'h03; expected[1]=8'h9f; expected[2]=8'h25; expected[3]=8'h0d;
        expected[4]=8'h99; expected[5]=8'h49; expected[6]=8'h41; expected[7]=8'h1f;
        expected[8]=8'h01; expected[9]=8'h09; expected[10]=8'hff;
        shapes[0]=15'b111101101101111; shapes[1]=15'b010110010010111; shapes[2]=15'b111001111100111;
        shapes[3]=15'b111001111001111; shapes[4]=15'b101101111001001; shapes[5]=15'b111100111001111;
        shapes[6]=15'b111100111101111; shapes[7]=15'b111001010010010; shapes[8]=15'b111101111101111;
        shapes[9]=15'b111101111001111;
        failures=0; checks=0;
        force p.scan=150;
        for (i=0;i<8;i=i+1) begin
            force p.position=i;
            #1;
            if (com!==(8'h80>>i) || seg!==expected[i]) failures=failures+1;
        end
        force p.position=7;
        digits=32'hfffffff9; #1; if (seg!==expected[9]) failures=failures+1;
        digits=32'hfffffff8; #1; if (seg!==expected[8]) failures=failures+1;
        digits=32'hffffffff; #1; if (seg!==expected[10]) failures=failures+1;
        force p.scan=2; #1; if (com!==0) failures=failures+1;
        force v.phase=1;
        for (m=0;m<2;m=m+1) begin // frozen camera and dashboard
            for (s=1;s<=10;s=s+1) begin
                cmd=(m ? 32'h06000000 : 32'ha0000000) | 32'h10000000 | (s<<20);
                frame_blank;
                for (py=13;py<=26;py=py+1) begin
                    for (px=444;px<=462;px=px+1) begin
                        ix=521-px; iy=283-py; force v.x=ix; force v.y=iy;
                        gx=px-(s==10 ? 447 : 451); gy=py-15;
                        value=s;
                        if (s==10) begin value=gx>=8 ? 0 : 1; if (gx>=8) gx=gx-8; end
                        expect_ink=0;
                        if (gx>=0 && gx<6 && gy>=0 && gy<10) expect_ink=shapes[value][14-(gy/2)*3-gx/2];
                        #1; clk=1; #1;
                        if (out!==(expect_ink ? 16'hffff : 16'h2251)) failures=failures+1;
                        clk=0; checks=checks+1;
                    end
                end
                ix=521-438; iy=283-4; force v.x=ix; force v.y=iy; #1;
                if(v.badge!==0) failures=failures+1;
                ix=521-454; force v.x=ix; #1; if(v.badge!==1) failures=failures+1;
            end
        end
        cmd=32'h06000000; frame_blank; ix=521-454; iy=283-5; force v.x=ix; force v.y=iy; #1; if(v.badge!==0) failures=failures+1;
        cmd=32'h1e900000; #1; if(v.badge!==0) failures=failures+1;
        if(failures) $display("FAIL %0d",failures);
        else $display("PASS physical segment encoding and %0d TFT output samples",checks);
        $finish;
    end
endmodule
