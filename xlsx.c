/* xlsx.c - Escritor minimo de .xlsx, C puro. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <math.h>
#include "xlsx.h"

/* ---------- buffer de texto ---------- */
typedef struct { char *p; size_t n, cap; } Buf;
static void bput(Buf *b, const char *s) {
    size_t l = strlen(s);
    if (b->n + l + 1 > b->cap) { b->cap = (b->n + l + 1) * 2; b->p = (char *)realloc(b->p, b->cap); }
    memcpy(b->p + b->n, s, l + 1);
    b->n += l;
}
static void bf(Buf *b, const char *fmt, ...) {
    char t[4096];
    va_list ap; va_start(ap, fmt); vsnprintf(t, sizeof t, fmt, ap); va_end(ap);
    bput(b, t);
}
static void besc(Buf *b, const char *s) {
    char t[2];
    t[1] = 0;
    for (; *s; s++) {
        switch (*s) {
            case '&': bput(b, "&amp;"); break;
            case '<': bput(b, "&lt;"); break;
            case '>': bput(b, "&gt;"); break;
            case '"': bput(b, "&quot;"); break;
            default: t[0] = *s; bput(b, t);
        }
    }
}

void xl_colname(int c, char *out) {
    char t[8]; int k = 0;
    c++;
    while (c > 0) { int m = (c - 1) % 26; t[k++] = (char)('A' + m); c = (c - 1) / 26; }
    for (int i = 0; i < k; i++) out[i] = t[k - 1 - i];
    out[k] = 0;
}

/* ---------- modelo ---------- */
typedef struct { int r, c, style, isstr; double v; char *s; } Cell;
typedef struct { char *xml; int c1, r1, c2, r2; } Chart;
struct XSheet {
    char name[40];
    Cell *cells; int ncells, capcells;
    double width[64];
    int merges[64][4], nmerges;
    Buf cf; int prio;
    Chart ch[40]; int nch;
};
struct XBook { XSheet *sh[16]; int n; };

XBook *xb_new(void) { return (XBook *)calloc(1, sizeof(XBook)); }
XSheet *xb_sheet(XBook *b, const char *name) {
    XSheet *s = (XSheet *)calloc(1, sizeof(XSheet));
    strncpy(s->name, name, 39);
    s->prio = 1;
    b->sh[b->n++] = s;
    return s;
}
static Cell *newcell(XSheet *s, int r, int c, int style) {
    if (s->ncells >= s->capcells) {
        s->capcells = s->capcells ? s->capcells * 2 : 256;
        s->cells = (Cell *)realloc(s->cells, s->capcells * sizeof(Cell));
    }
    Cell *x = &s->cells[s->ncells++];
    memset(x, 0, sizeof *x);
    x->r = r; x->c = c; x->style = style;
    return x;
}
void xs_num(XSheet *s, int r, int c, double v, int style) {
    Cell *x = newcell(s, r, c, style);
    if (isnan(v) || isinf(v)) { x->isstr = 1; x->s = strdup("n/d"); }
    else x->v = v;
}
void xs_str(XSheet *s, int r, int c, const char *t, int style) {
    Cell *x = newcell(s, r, c, style);
    x->isstr = 1; x->s = strdup(t);
}
void xs_width(XSheet *s, int c, double w) { if (c >= 0 && c < 64) s->width[c] = w; }
void xs_merge(XSheet *s, int r1, int c1, int r2, int c2) {
    if (s->nmerges >= 64) return;
    int *m = s->merges[s->nmerges++];
    m[0] = r1; m[1] = c1; m[2] = r2; m[3] = c2;
}
void xs_cf_cellis(XSheet *s, const char *sq, int val, int dxf) {
    bf(&s->cf, "<conditionalFormatting sqref=\"%s\"><cfRule type=\"cellIs\" dxfId=\"%d\" priority=\"%d\" operator=\"equal\"><formula>%d</formula></cfRule></conditionalFormatting>", sq, dxf, s->prio++, val);
}
void xs_cf_colorscale(XSheet *s, const char *sq) {
    bf(&s->cf, "<conditionalFormatting sqref=\"%s\"><cfRule type=\"colorScale\" priority=\"%d\"><colorScale><cfvo type=\"num\" val=\"-1\"/><cfvo type=\"num\" val=\"0\"/><cfvo type=\"num\" val=\"1\"/><color rgb=\"FFF8696B\"/><color rgb=\"FFFFFFFF\"/><color rgb=\"FF63BE7B\"/></colorScale></cfRule></conditionalFormatting>", sq, s->prio++);
}
void xs_cf_databar(XSheet *s, const char *sq, unsigned rgb) {
    bf(&s->cf, "<conditionalFormatting sqref=\"%s\"><cfRule type=\"dataBar\" priority=\"%d\"><dataBar><cfvo type=\"num\" val=\"0\"/><cfvo type=\"max\"/><color rgb=\"FF%06X\"/></dataBar></cfRule></conditionalFormatting>", sq, s->prio++, rgb);
}
void xs_chart(XSheet *s, char *xml, int c1, int r1, int c2, int r2) {
    if (s->nch >= 40) { free(xml); return; }
    Chart *c = &s->ch[s->nch++];
    c->xml = xml; c->c1 = c1; c->r1 = r1; c->c2 = c2; c->r2 = r2;
}

/* ---------- graficos ---------- */
static void titulo_xml(Buf *b, const char *t) {
    bput(b, "<c:title><c:tx><c:rich><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>");
    besc(b, t);
    bput(b, "</a:t></a:r></a:p></c:rich></c:tx><c:overlay val=\"0\"/></c:title>");
}
static void cab_chart(Buf *b, const char *titulo) {
    bput(b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><c:chart>");
    if (titulo) { titulo_xml(b, titulo); bput(b, "<c:autoTitleDeleted val=\"0\"/>"); }
    else bput(b, "<c:autoTitleDeleted val=\"1\"/>");
    bput(b, "<c:plotArea><c:layout/>");
}
static void serie_tx(Buf *b, const char *name) {
    bput(b, "<c:tx><c:v>"); besc(b, name ? name : ""); bput(b, "</c:v></c:tx>");
}
static void fin_chart(Buf *b, int leyenda, int ocultar0) {
    bput(b, "</c:plotArea>");
    if (leyenda) {
        bput(b, "<c:legend><c:legendPos val=\"b\"/>");
        if (ocultar0) bput(b, "<c:legendEntry><c:idx val=\"0\"/><c:delete val=\"1\"/></c:legendEntry>");
        bput(b, "<c:overlay val=\"0\"/></c:legend>");
    }
    bput(b, "<c:plotVisOnly val=\"1\"/></c:chart></c:chartSpace>");
}

char *xc_bar(const char *titulo, const char *xt, const char *yt, int horiz,
             int apilado, int leyenda, int ocultar0, int n, const XSer *ser) {
    Buf b = {0};
    cab_chart(&b, titulo);
    bf(&b, "<c:barChart><c:barDir val=\"%s\"/><c:grouping val=\"%s\"/><c:varyColors val=\"0\"/>",
       horiz ? "bar" : "col", apilado ? "stacked" : "clustered");
    for (int i = 0; i < n; i++) {
        bf(&b, "<c:ser><c:idx val=\"%d\"/><c:order val=\"%d\"/>", i, i);
        serie_tx(&b, ser[i].name);
        if (ser[i].mode == 1) bput(&b, "<c:spPr><a:noFill/><a:ln><a:noFill/></a:ln></c:spPr>");
        else bf(&b, "<c:spPr><a:solidFill><a:srgbClr val=\"%06X\"/></a:solidFill><a:ln w=\"9525\"><a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></a:ln></c:spPr>", ser[i].rgb);
        bput(&b, "<c:invertIfNegative val=\"0\"/>");
        bf(&b, "<c:cat><c:strRef><c:f>%s</c:f></c:strRef></c:cat>", ser[i].cat);
        bf(&b, "<c:val><c:numRef><c:f>%s</c:f></c:numRef></c:val></c:ser>", ser[i].val);
    }
    bf(&b, "<c:gapWidth val=\"%d\"/>", apilado ? 60 : 15);
    if (apilado) bput(&b, "<c:overlap val=\"100\"/>");
    bput(&b, "<c:axId val=\"111\"/><c:axId val=\"112\"/></c:barChart>");
    bf(&b, "<c:catAx><c:axId val=\"111\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"%s\"/>", horiz ? "l" : "b");
    if (xt) titulo_xml(&b, xt);
    bput(&b, "<c:numFmt formatCode=\"General\" sourceLinked=\"0\"/><c:majorTickMark val=\"out\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"nextTo\"/><c:crossAx val=\"112\"/><c:crosses val=\"autoZero\"/><c:auto val=\"1\"/><c:lblAlgn val=\"ctr\"/><c:lblOffset val=\"100\"/><c:noMultiLvlLbl val=\"0\"/></c:catAx>");
    bf(&b, "<c:valAx><c:axId val=\"112\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"%s\"/><c:majorGridlines/>", horiz ? "b" : "l");
    if (yt) titulo_xml(&b, yt);
    bput(&b, "<c:numFmt formatCode=\"General\" sourceLinked=\"0\"/><c:majorTickMark val=\"out\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"nextTo\"/><c:crossAx val=\"111\"/><c:crosses val=\"autoZero\"/><c:crossBetween val=\"between\"/></c:valAx>");
    fin_chart(&b, leyenda, ocultar0);
    return b.p;
}

char *xc_scatter(const char *titulo, const char *xt, const char *yt, int n, const XSer *ser) {
    Buf b = {0};
    cab_chart(&b, titulo);
    bput(&b, "<c:scatterChart><c:scatterStyle val=\"lineMarker\"/><c:varyColors val=\"0\"/>");
    for (int i = 0; i < n; i++) {
        bf(&b, "<c:ser><c:idx val=\"%d\"/><c:order val=\"%d\"/>", i, i);
        serie_tx(&b, ser[i].name);
        if (ser[i].mode == 1) {
            bf(&b, "<c:spPr><a:ln w=\"28575\"><a:solidFill><a:srgbClr val=\"%06X\"/></a:solidFill></a:ln></c:spPr><c:marker><c:symbol val=\"none\"/></c:marker>", ser[i].rgb);
        } else {
            bput(&b, "<c:spPr><a:ln w=\"19050\"><a:noFill/></a:ln></c:spPr>");
            bf(&b, "<c:marker><c:symbol val=\"%s\"/><c:size val=\"%d\"/><c:spPr><a:solidFill><a:srgbClr val=\"%06X\"/></a:solidFill><a:ln w=\"9525\"><a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></a:ln></c:spPr></c:marker>",
               ser[i].mode == 2 ? "diamond" : "circle", ser[i].mode == 2 ? 12 : 8, ser[i].rgb);
        }
        bf(&b, "<c:xVal><c:numRef><c:f>%s</c:f></c:numRef></c:xVal><c:yVal><c:numRef><c:f>%s</c:f></c:numRef></c:yVal><c:smooth val=\"0\"/></c:ser>", ser[i].xv, ser[i].yv);
    }
    bput(&b, "<c:axId val=\"211\"/><c:axId val=\"212\"/></c:scatterChart>");
    for (int a = 0; a < 2; a++) {
        bf(&b, "<c:valAx><c:axId val=\"%d\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"%s\"/>%s",
           a == 0 ? 211 : 212, a == 0 ? "b" : "l", a == 0 ? "" : "<c:majorGridlines/>");
        if (a == 0 && xt) titulo_xml(&b, xt);
        if (a == 1 && yt) titulo_xml(&b, yt);
        bf(&b, "<c:numFmt formatCode=\"General\" sourceLinked=\"0\"/><c:majorTickMark val=\"out\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"nextTo\"/><c:crossAx val=\"%d\"/><c:crosses val=\"autoZero\"/><c:crossBetween val=\"midCat\"/></c:valAx>", a == 0 ? 212 : 211);
    }
    fin_chart(&b, 1, 0);
    return b.p;
}

/* ---------- estilos ---------- */
static const char *DARK[XSEC]  = {"1F4E78", "548235", "C55A11", "7030A0", "17808B", "C00000", "BF8F00"};
static const char *LIGHT[XSEC] = {"DDEBF7", "E2EFDA", "FCE4D6", "E4DFEC", "DAF1F3", "F8D7DA", "FFF2CC"};
static const char *DXF[10] = {"FFC7CE", "C6EFCE", "FFEB9C", "BDD7EE", "E4C1F9", "F8CBAD", "B4E5E0", "D9D9D9", "FFD966", "C9B8E8"};

static char *estilos_xml(void) {
    Buf b = {0};
    bput(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">");
    bput(&b, "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"0.0000\"/></numFmts>");
    bput(&b, "<fonts count=\"4\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font>"
             "<font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font>"
             "<font><b/><sz val=\"14\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font>"
             "<font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>");
    bf(&b, "<fills count=\"%d\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>", 2 + XSEC * 2);
    for (int s = 0; s < XSEC; s++)
        bf(&b, "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF%s\"/><bgColor indexed=\"64\"/></patternFill></fill>"
               "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF%s\"/><bgColor indexed=\"64\"/></patternFill></fill>", DARK[s], LIGHT[s]);
    bput(&b, "</fills><borders count=\"2\"><border><left/><right/><top/><bottom/><diagonal/></border>"
             "<border><left style=\"thin\"><color rgb=\"FFBFBFBF\"/></left><right style=\"thin\"><color rgb=\"FFBFBFBF\"/></right>"
             "<top style=\"thin\"><color rgb=\"FFBFBFBF\"/></top><bottom style=\"thin\"><color rgb=\"FFBFBFBF\"/></bottom><diagonal/></border></borders>");
    bput(&b, "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>");
    bf(&b, "<cellXfs count=\"%d\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>", 1 + XSEC * 9);
    for (int s = 0; s < XSEC; s++) {
        int fd = 2 + s * 2, fl = 3 + s * 2;
        bf(&b, "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"%d\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyAlignment=\"1\"><alignment horizontal=\"left\" vertical=\"center\"/></xf>", fd);
        bf(&b, "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"%d\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\" vertical=\"center\" wrapText=\"1\"/></xf>", fd);
        bf(&b, "<xf numFmtId=\"0\" fontId=\"3\" fillId=\"%d\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\"/>", fl);
        bf(&b, "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\"/>");
        bf(&b, "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"%d\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyFill=\"1\" applyBorder=\"1\"/>", fl);
        bf(&b, "<xf numFmtId=\"1\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>");
        bf(&b, "<xf numFmtId=\"1\" fontId=\"0\" fillId=\"%d\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>", fl);
        bf(&b, "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\"/>");
        bf(&b, "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"%d\" borderId=\"1\" xfId=\"0\" applyFill=\"1\" applyBorder=\"1\"/>", fl);
    }
    bput(&b, "</cellXfs><cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>");
    bput(&b, "<dxfs count=\"10\">");
    for (int i = 0; i < 10; i++)
        bf(&b, "<dxf><fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF%s\"/><bgColor rgb=\"FF%s\"/></patternFill></fill></dxf>", DXF[i], DXF[i]);
    bput(&b, "</dxfs></styleSheet>");
    return b.p;
}

/* ---------- hojas ---------- */
static int cellcmp(const void *a, const void *b) {
    const Cell *x = (const Cell *)a, *y = (const Cell *)b;
    return x->r != y->r ? x->r - y->r : x->c - y->c;
}

static char *hoja_xml(XSheet *s, int tiene_dibujo) {
    Buf b = {0};
    bput(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">");
    bput(&b, "<sheetViews><sheetView showGridLines=\"0\" workbookViewId=\"0\"/></sheetViews><sheetFormatPr defaultRowHeight=\"15\"/>");
    int hay = 0;
    for (int c = 0; c < 64; c++) if (s->width[c] > 0) hay = 1;
    if (hay) {
        bput(&b, "<cols>");
        for (int c = 0; c < 64; c++)
            if (s->width[c] > 0) bf(&b, "<col min=\"%d\" max=\"%d\" width=\"%.2f\" customWidth=\"1\"/>", c + 1, c + 1, s->width[c]);
        bput(&b, "</cols>");
    }
    qsort(s->cells, s->ncells, sizeof(Cell), cellcmp);
    bput(&b, "<sheetData>");
    int row = -1;
    for (int i = 0; i < s->ncells; i++) {
        Cell *x = &s->cells[i];
        if (x->r != row) {
            if (row >= 0) bput(&b, "</row>");
            row = x->r;
            bf(&b, "<row r=\"%d\"%s>", row + 1, (x->style >= 1 && (x->style - 1) % 9 == X_TITLE) ? " ht=\"26\" customHeight=\"1\"" : "");
        }
        char col[8]; xl_colname(x->c, col);
        if (x->isstr) {
            bf(&b, "<c r=\"%s%d\" s=\"%d\" t=\"inlineStr\"><is><t xml:space=\"preserve\">", col, x->r + 1, x->style);
            besc(&b, x->s);
            bput(&b, "</t></is></c>");
        } else {
            bf(&b, "<c r=\"%s%d\" s=\"%d\"><v>%.12g</v></c>", col, x->r + 1, x->style, x->v);
        }
    }
    if (row >= 0) bput(&b, "</row>");
    bput(&b, "</sheetData>");
    if (s->nmerges) {
        bf(&b, "<mergeCells count=\"%d\">", s->nmerges);
        for (int i = 0; i < s->nmerges; i++) {
            char a[8], z[8]; xl_colname(s->merges[i][1], a); xl_colname(s->merges[i][3], z);
            bf(&b, "<mergeCell ref=\"%s%d:%s%d\"/>", a, s->merges[i][0] + 1, z, s->merges[i][2] + 1);
        }
        bput(&b, "</mergeCells>");
    }
    if (s->cf.p) bput(&b, s->cf.p);
    if (tiene_dibujo) bput(&b, "<drawing r:id=\"rId1\"/>");
    bput(&b, "</worksheet>");
    return b.p;
}

static char *dibujo_xml(XSheet *s) {
    Buf b = {0};
    bput(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">");
    for (int i = 0; i < s->nch; i++) {
        Chart *c = &s->ch[i];
        bf(&b, "<xdr:twoCellAnchor><xdr:from><xdr:col>%d</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>%d</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from>"
               "<xdr:to><xdr:col>%d</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>%d</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to>"
               "<xdr:graphicFrame macro=\"\"><xdr:nvGraphicFramePr><xdr:cNvPr id=\"%d\" name=\"Grafico %d\"/><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr>"
               "<xdr:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\">"
               "<c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"rId%d\"/>"
               "</a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/></xdr:twoCellAnchor>",
           c->c1, c->r1, c->c2, c->r2, i + 2, i + 1, i + 1);
    }
    bput(&b, "</xdr:wsDr>");
    return b.p;
}

/* ---------- ZIP (sin compresion) ---------- */
typedef struct { char name[96]; uint32_t crc, size, off; } ZE;
typedef struct { FILE *f; ZE e[512]; int n; uint32_t pos; } Zip;
static uint32_t crctab[256]; static int crcok;
static uint32_t crc32b(const unsigned char *d, size_t n) {
    if (!crcok) {
        for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; crctab[i] = c; }
        crcok = 1;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = crctab[(c ^ d[i]) & 255] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
static void w16(Zip *z, unsigned v) { fputc(v & 255, z->f); fputc((v >> 8) & 255, z->f); z->pos += 2; }
static void w32(Zip *z, uint32_t v) { w16(z, v & 0xFFFF); w16(z, v >> 16); }
static void wb(Zip *z, const void *d, size_t n) { fwrite(d, 1, n, z->f); z->pos += (uint32_t)n; }
#define DOSDATE ((2026 - 1980) << 9 | 12 << 5 | 10)
static void zadd(Zip *z, const char *name, const char *data) {
    size_t len = strlen(data);
    if (z->n >= 512) return;
    ZE *e = &z->e[z->n++];
    strncpy(e->name, name, 95);
    e->crc = crc32b((const unsigned char *)data, len);
    e->size = (uint32_t)len;
    e->off = z->pos;
    w32(z, 0x04034b50); w16(z, 20); w16(z, 0); w16(z, 0); w16(z, 0); w16(z, DOSDATE);
    w32(z, e->crc); w32(z, e->size); w32(z, e->size); w16(z, (unsigned)strlen(name)); w16(z, 0);
    wb(z, name, strlen(name));
    wb(z, data, len);
}

/* ---------- cache de datos dentro de los graficos (para vistas previas) ---------- */
static int colidx(const char *p, int *len) {
    int c = 0, k = 0;
    while (p[k] >= 'A' && p[k] <= 'Z') { c = c * 26 + (p[k] - 'A' + 1); k++; }
    *len = k;
    return c - 1;
}
static Cell *buscar(XSheet *s, int r, int c) {
    for (int i = 0; i < s->ncells; i++) if (s->cells[i].r == r && s->cells[i].c == c) return &s->cells[i];
    return NULL;
}
static char *con_cache(XBook *bk, const char *xml) {
    Buf o = {0};
    const char *p = xml, *q;
    while ((q = strstr(p, "<c:f>")) != NULL) {
        const char *ini = q + 5, *fin = strstr(ini, "</c:f>");
        if (!fin) break;
        /* copiar hasta el final de </c:f> */
        char *tmp = (char *)malloc((size_t)(fin + 6 - p) + 1);
        memcpy(tmp, p, (size_t)(fin + 6 - p)); tmp[fin + 6 - p] = 0;
        bput(&o, tmp); free(tmp);
        int esnum = strncmp(fin + 6, "</c:numRef>", 11) == 0;
        /* interpretar 'Hoja'!$A$1:$B$5 */
        char hoja[64] = ""; int r1 = 0, r2 = 0, c1 = 0, c2 = 0, ok = 0;
        const char *a = ini;
        if (*a == '\'') {
            const char *e = strchr(a + 1, '\'');
            if (e && e[1] == '!' && (size_t)(e - a - 1) < sizeof hoja) {
                memcpy(hoja, a + 1, (size_t)(e - a - 1)); hoja[e - a - 1] = 0;
                const char *x = e + 2; int l;
                if (*x == '$') x++;
                c1 = colidx(x, &l); x += l; if (*x == '$') x++;
                r1 = atoi(x) - 1; while (*x >= '0' && *x <= '9') x++;
                if (*x == ':') {
                    x++; if (*x == '$') x++;
                    c2 = colidx(x, &l); x += l; if (*x == '$') x++;
                    r2 = atoi(x) - 1; ok = 1;
                }
            }
        }
        XSheet *sh = NULL;
        if (ok) for (int i = 0; i < bk->n; i++) if (strcmp(bk->sh[i]->name, hoja) == 0) sh = bk->sh[i];
        if (sh) {
            int cnt = (r2 - r1 + 1) * (c2 - c1 + 1), idx = 0;
            bput(&o, esnum ? "<c:numCache><c:formatCode>General</c:formatCode>" : "<c:strCache>");
            bf(&o, "<c:ptCount val=\"%d\"/>", cnt);
            for (int r = r1; r <= r2; r++)
                for (int c = c1; c <= c2; c++, idx++) {
                    Cell *x = buscar(sh, r, c);
                    if (!x) continue;
                    bf(&o, "<c:pt idx=\"%d\"><c:v>", idx);
                    if (x->isstr) besc(&o, x->s); else bf(&o, "%.12g", x->v);
                    bput(&o, "</c:v></c:pt>");
                }
            bput(&o, esnum ? "</c:numCache>" : "</c:strCache>");
        }
        p = fin + 6;
    }
    bput(&o, p);
    return o.p;
}

int xb_save(XBook *bk, const char *ruta) {
    Zip *z = (Zip *)calloc(1, sizeof(Zip));
    z->f = fopen(ruta, "wb");
    if (!z->f) { free(z); return 0; }
    char nm[96];
    Buf ct = {0}, wbx = {0}, wrel = {0};

    bput(&ct, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\"><Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>"
              "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
              "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>");
    bput(&wbx, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><bookViews><workbookView/></bookViews><sheets>");
    bput(&wrel, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">");

    int nchart = 0, ndraw = 0;
    char *hojas[16], *dibs[16];
    for (int i = 0; i < bk->n; i++) {
        XSheet *s = bk->sh[i];
        bf(&ct, "<Override PartName=\"/xl/worksheets/sheet%d.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>", i + 1);
        bf(&wbx, "<sheet name=\""); besc(&wbx, s->name); bf(&wbx, "\" sheetId=\"%d\" r:id=\"rId%d\"/>", i + 1, i + 1);
        bf(&wrel, "<Relationship Id=\"rId%d\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet%d.xml\"/>", i + 1, i + 1);
        hojas[i] = hoja_xml(s, s->nch > 0);
        dibs[i] = s->nch ? dibujo_xml(s) : NULL;
    }
    bf(&wrel, "<Relationship Id=\"rId%d\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/></Relationships>", bk->n + 1);
    bput(&wbx, "</sheets></workbook>");

    /* graficos y dibujos: contenido y relaciones */
    for (int i = 0; i < bk->n; i++) {
        XSheet *s = bk->sh[i];
        if (!s->nch) continue;
        ndraw++;
        bf(&ct, "<Override PartName=\"/xl/drawings/drawing%d.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawing+xml\"/>", ndraw);
        for (int k = 0; k < s->nch; k++)
            bf(&ct, "<Override PartName=\"/xl/charts/chart%d.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawingml.chart+xml\"/>", nchart + k + 1);
        nchart += s->nch;
    }
    bput(&ct, "</Types>");

    zadd(z, "[Content_Types].xml", ct.p);
    zadd(z, "_rels/.rels", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>");
    zadd(z, "xl/workbook.xml", wbx.p);
    zadd(z, "xl/_rels/workbook.xml.rels", wrel.p);
    char *st = estilos_xml();
    zadd(z, "xl/styles.xml", st);
    free(st);

    int dn = 0, cn = 0;
    for (int i = 0; i < bk->n; i++) {
        XSheet *s = bk->sh[i];
        sprintf(nm, "xl/worksheets/sheet%d.xml", i + 1);
        zadd(z, nm, hojas[i]);
        if (!s->nch) continue;
        dn++;
        sprintf(nm, "xl/worksheets/_rels/sheet%d.xml.rels", i + 1);
        char t[512];
        sprintf(t, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/drawing\" Target=\"../drawings/drawing%d.xml\"/></Relationships>", dn);
        zadd(z, nm, t);
        sprintf(nm, "xl/drawings/drawing%d.xml", dn);
        zadd(z, nm, dibs[i]);
        Buf dr = {0};
        bput(&dr, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">");
        for (int k = 0; k < s->nch; k++) {
            bf(&dr, "<Relationship Id=\"rId%d\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart\" Target=\"../charts/chart%d.xml\"/>", k + 1, cn + k + 1);
            sprintf(nm, "xl/charts/chart%d.xml", cn + k + 1);
            { char *cx = con_cache(bk, s->ch[k].xml); zadd(z, nm, cx); free(cx); }
        }
        bput(&dr, "</Relationships>");
        sprintf(nm, "xl/drawings/_rels/drawing%d.xml.rels", dn);
        zadd(z, nm, dr.p);
        cn += s->nch;
        free(dr.p);
    }

    /* directorio central */
    uint32_t cd = z->pos;
    for (int i = 0; i < z->n; i++) {
        ZE *e = &z->e[i];
        w32(z, 0x02014b50); w16(z, 20); w16(z, 20); w16(z, 0); w16(z, 0); w16(z, 0); w16(z, DOSDATE);
        w32(z, e->crc); w32(z, e->size); w32(z, e->size); w16(z, (unsigned)strlen(e->name));
        w16(z, 0); w16(z, 0); w16(z, 0); w16(z, 0); w32(z, 0); w32(z, e->off);
        wb(z, e->name, strlen(e->name));
    }
    uint32_t cdsize = z->pos - cd;
    w32(z, 0x06054b50); w16(z, 0); w16(z, 0); w16(z, z->n); w16(z, z->n); w32(z, cdsize); w32(z, cd); w16(z, 0);
    fclose(z->f);
    free(z);
    return 1;
}
