#include "gcode_plot.h"
#include <assert.h>
#include <string.h>

static gcode_plot read_text(const char *text) {
    FILE *file = tmpfile();
    assert(file && fputs(text, file) >= 0);
    rewind(file);
    gcode_plot plot;
    gcode_plot_read(file, &plot);
    assert(fclose(file) == 0);
    return plot;
}

int main(void) {
    gcode_plot plot = read_text("%\r\nN10 G18 G21 G90 G0 X10 Z2\r\n"
                               "n20 g1z-12.5 F0.4 (Cut)\rX8\n"
                               "G91 G0 X.8 Z1.04\nM5 M30\nG2 X99\n%\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 4);
    assert(plot.points[0].x_um == 10000 && plot.points[0].z_um == 2000);
    assert(plot.points[1].motion != 0 && plot.points[1].z_um == -12500 && plot.points[1].x_um == 10000);
    assert(plot.points[2].motion != 0 && plot.points[2].x_um == 8000 && plot.points[2].z_um == -12500);
    assert(plot.points[3].motion == 0 && plot.points[3].x_um == 8800 && plot.points[3].z_um == -11460);

    assert(plot.points[1].line == 3 && plot.points[1].motion == 1);
    assert(plot.points[1].offset == strlen("%\r\nN10 G18 G21 G90 G0 X10 Z2\r\n"));
    assert(plot.points[2].line == 4 && plot.points[2].motion == 1);
    assert(plot.points[3].line == 5 && plot.points[3].motion == 0);
    plot = read_text("\xef\xbb\xbf" "G0 X30 Z2\r\n(Фаска)\nG1 X20 Z-7 ; Ёж");
    assert(plot.status==GCODE_PLOT_OK && plot.count==2);
    assert(plot.points[0].offset==0 && plot.points[1].line==3);
    assert(plot.points[1].offset==strlen("\xef\xbb\xbf" "G0 X30 Z2\r\n(Фаска)\n"));
    plot = read_text("G0 X30 Z2\n\xef\xbb\xbf" "G1 Z-5");
    assert(plot.status==GCODE_PLOT_UNSUPPORTED && plot.line==2 && !plot.count);
    plot = read_text("G0 X1 G20\nZ.5\nG21 G1 X25.3994 F1\nG91 Z.001\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 3);
    assert(plot.points[0].x_um == 25400 && plot.points[0].z_um == 12700);
    assert(plot.points[1].x_um == 25399 && plot.points[2].z_um == 12701);

    plot = read_text("G21 G7 G0 X40 Z2\nG91 G1 X-4 Z-2\nG90 G8 X9 Z-1\nG7 G20 X1 Z.5\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 4);
    assert(plot.points[0].x_um == 20000 && plot.points[0].z_um == 2000);
    assert(plot.points[1].x_um == 18000 && plot.points[1].z_um == 0);
    assert(plot.points[2].x_um == 9000 && plot.points[2].z_um == -1000);
    assert(plot.points[3].x_um == 12700 && plot.points[3].z_um == 12700);
    plot = read_text("G7 G0 X.001 Z0\nG1 X-.001 Z1\n");
    assert(plot.status == GCODE_PLOT_OK && plot.points[0].x_um == 1 && plot.points[1].x_um == -1);
    plot = read_text("G7 G8 G0 X20 Z0\n");
    assert(plot.status == GCODE_PLOT_INVALID && plot.line == 1 && plot.count == 0);

    plot = read_text("G0 X0 Z0\nG1 Z1\nG81 Z2 R1\n");
    assert(plot.status == GCODE_PLOT_UNSUPPORTED && plot.line == 3 && plot.count == 0);
    plot = read_text("G90 G91 G0 X0 Z0\n");
    assert(plot.status == GCODE_PLOT_INVALID && plot.line == 1 && plot.count == 0);
    plot = read_text("G91 G1 X.4 Z1\n");
    assert(plot.status == GCODE_PLOT_UNSUPPORTED && plot.count == 0);
    plot = read_text("G0 X0 Z0\nG80\nZ1\n");
    assert(plot.status == GCODE_PLOT_UNSUPPORTED && plot.line == 3);
    plot = read_text("G0 X0 Z0\nG1 X1 Y2\n");
    assert(plot.status == GCODE_PLOT_UNSUPPORTED && plot.line == 2);
    plot = read_text("G0 X0 Z0\nG1 Z1\nM98 P1\n");
    assert(plot.status == GCODE_PLOT_UNSUPPORTED && plot.line == 3);
    plot = read_text("G0 X1 Z1 ; only starting point\n");
    assert(plot.status == GCODE_PLOT_EMPTY && plot.count == 0);
    plot = read_text("G0 X1 X2 Z1\n");
    assert(plot.status == GCODE_PLOT_INVALID && plot.count == 0);
    plot = read_text("G0 X0 Z0\nG1 X.0012345\n");
    assert(plot.status == GCODE_PLOT_INVALID && plot.line == 2);
    plot = read_text("G20 G0 X1000000 Z0\n");
    assert(plot.status == GCODE_PLOT_LIMIT && plot.count == 0);
    plot = read_text("G0 X0 Z0\n(unterminated");
    assert(plot.status == GCODE_PLOT_INVALID && plot.line == 2);
    plot = read_text("%\nG0 X0 Z0\nG1 X12.375\n%\nG2 X10\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 2);

    plot = read_text("G18 G90 G0 X0 Z10\nG3 X10 Z0 K-10 F0.15\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 7);
    for (unsigned i=1;i<plot.count;i++) {
        assert(plot.points[i].line==2 && plot.points[i].motion==3);
        assert(plot.points[i].offset==strlen("G18 G90 G0 X0 Z10\n"));
    }
    assert(plot.points[3].x_um == 7071 && plot.points[3].z_um == 7071);
    assert(plot.points[6].x_um == 10000 && plot.points[6].z_um == 0 && plot.points[6].motion != 0);

    plot = read_text("G18 G7 G0 X20 Z10\nG3 X0 Z0 I-10\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 7);
    for (unsigned i=1;i<plot.count;i++) {
        assert(plot.points[i].line==2 && plot.points[i].motion==3);
        assert(plot.points[i].offset==strlen("G18 G7 G0 X20 Z10\n"));
    }
    assert(plot.points[3].x_um == 7071 && plot.points[3].z_um == 2929);
    assert(plot.points[6].x_um == 0 && plot.points[6].z_um == 0);
    plot = read_text("G18 G7 G0 X40 Z0\nG90.1 G3 X20 Z-10 I10 K0\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 7);
    assert(plot.points[3].x_um == 17071 && plot.points[3].z_um == -7071);
    plot = read_text("G0 X0 Z10\nG7 G2 X20 Z0 R10\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 7);
    assert(plot.points[3].x_um == 2929 && plot.points[3].z_um == 2929);

    plot = read_text("G0 X0 Z10\nG2 X10 Z0 R10\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 7);
    assert(plot.points[3].x_um == 2929 && plot.points[3].z_um == 2929);
    plot = read_text("G0 X0 Z10\nG3 X10 Z0 R-10\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 19);
    assert(plot.points[9].x_um == 17071 && plot.points[9].z_um == 17071);

    plot = read_text("G0 X0 Z10\nG90.1 G2 I0 K0\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 25);
    assert(plot.points[6].x_um == -10000 && plot.points[6].z_um == 0);
    assert(plot.points[24].x_um == 0 && plot.points[24].z_um == 10000);
    plot = read_text("G0 X0 Z10\nG91.1 G91 G3 X10 Z-10 K-10\n");
    assert(plot.status == GCODE_PLOT_OK && plot.count == 7);
    assert(plot.points[6].x_um == 10000 && plot.points[6].z_um == 0);

    plot = read_text("G0 X0 Z10\nG3 X10 Z0 R1\n");
    assert(plot.status == GCODE_PLOT_INVALID && plot.line == 2 && plot.count == 0);
    plot = read_text("G0 X0 Z10\nG3 X10 Z0 R10 K-10\n");
    assert(plot.status == GCODE_PLOT_INVALID && plot.line == 2 && plot.count == 0);
    plot = read_text("G0 X0 Z10\nG3 X10 Z0 I.1 K-10\n");
    assert(plot.status == GCODE_PLOT_INVALID && plot.line == 2 && plot.count == 0);
    plot = read_text("G0 X0 Z10\nG90.1 G2 K0\n");
    assert(plot.status == GCODE_PLOT_INVALID && plot.line == 2 && plot.count == 0);
    plot = read_text("G2 X1 Z2 R3\n");
    assert(plot.status == GCODE_PLOT_UNSUPPORTED && plot.line == 1 && plot.count == 0);

    plot=read_text("G0 X2 Z0\r\n; comment\r\n\r\nG81 X2 Z-4 R2");
    assert(plot.status==GCODE_PLOT_UNSUPPORTED && plot.line==4 && plot.count==0);
    assert(plot.line_offset==strlen("G0 X2 Z0\r\n; comment\r\n\r\n"));
    assert(!strcmp(plot.excerpt,"G81 X2 Z-4 R2"));
    assert(plot.reason==PLOT_REASON_CODE && !strcmp(plot.word,"G81"));
    plot=read_text("N20 (G81) g76X4");
    assert(plot.reason==PLOT_REASON_CODE && !strcmp(plot.word,"g76") && !plot.count);
    plot=read_text("G 81 X4");
    assert(plot.reason==PLOT_REASON_CODE && !strcmp(plot.word,"G81"));
    plot=read_text("M1000000.000000");
    assert(plot.reason==PLOT_REASON_CODE && !strcmp(plot.word,"M1000000.000000"));
    plot=read_text("G0 X4 X8 Z0");
    assert(plot.reason==PLOT_REASON_DUPLICATE && !strcmp(plot.word,"X8"));
    plot=read_text("G0 X8 Z0 G1");
    assert(plot.reason==PLOT_REASON_CONFLICT && !strcmp(plot.word,"G1"));
    plot=read_text("G91 G1 X1");
    assert(plot.reason==PLOT_REASON_START && !plot.word[0]);
    plot=read_text("G1 Z-");
    assert(plot.reason==PLOT_REASON_NUMBER && !strcmp(plot.word,"Z-"));
    plot=read_text("(broken");
    assert(plot.reason==PLOT_REASON_COMMENT);
    plot=read_text("G0 X0 Z0\nG2 X40 Z0 R1");
    assert(plot.reason==PLOT_REASON_ARC && !plot.count);
    plot=read_text("G0 X4 Z0\nG1 Z1");
    assert(plot.reason==PLOT_REASON_NONE && !plot.word[0]);
    plot=read_text("G0 X2 Z0\rG1 X4\rG3 X42 Z-1 I0 K0");
    assert(plot.status==GCODE_PLOT_INVALID && plot.line==3 && plot.line_offset==strlen("G0 X2 Z0\rG1 X4\r"));
    plot=read_text("G1 Z-");
    assert(plot.status==GCODE_PLOT_INVALID && plot.line==1 && plot.line_offset==0);
    FILE *file = tmpfile();
    assert(file);
    fputs("G0 X0 Z0\nG91 G1\n", file);
    for (unsigned i = 0; i < GCODE_PLOT_POINTS; i++) fputs("Z1\n", file);
    rewind(file);
    gcode_plot_read(file, &plot);
    assert(plot.status == GCODE_PLOT_LIMIT && plot.line == GCODE_PLOT_POINTS+2 && plot.count == 0);
    assert(plot.reason==PLOT_REASON_POINTS);
    assert(fclose(file) == 0);

    file = tmpfile();
    assert(file);
    const char edge[]="G0 X0 Z0\nG1 Z1";
    for (unsigned i=0;i<GCODE_PLOT_BYTES-(sizeof(edge)-1);++i)fputc('\n',file);
    fputs(edge,file);
    rewind(file);
    gcode_plot_read(file,&plot);
    assert(plot.status==GCODE_PLOT_OK && plot.count==2);
    assert(plot.points[1].offset==GCODE_PLOT_BYTES-strlen("G1 Z1"));
    assert(plot.points[1].line==GCODE_PLOT_BYTES-(sizeof(edge)-1)+2);
    assert(fclose(file)==0);

    file = tmpfile();
    assert(file);
    for (unsigned i = 0; i < GCODE_PLOT_BYTES; i++) fputs("\n", file);
    fputs("G0 X0 Z0\nG1 Z2\n", file);
    rewind(file);
    gcode_plot_read(file, &plot);
    assert(plot.status == GCODE_PLOT_LIMIT && plot.line == GCODE_PLOT_BYTES+1 && plot.count == 0);
    assert(fclose(file) == 0);
    return 0;
}
