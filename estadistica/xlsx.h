/* xlsx.h - Escritor minimo de archivos .xlsx en C puro (sin librerias externas).
 * Genera hojas con colores, bordes, formato condicional y graficos de Excel. */
#ifndef XLSX_H
#define XLSX_H

enum { X_TITLE, X_HEAD, X_LABEL, X_NUM, X_NUMALT, X_INT, X_INTALT, X_TXT, X_TXTALT };
#define XSEC 7                         /* 7 paletas de color (secciones 0..6) */
#define XS(sec, kind) (1 + (sec) * 9 + (kind))

typedef struct XSheet XSheet;
typedef struct XBook XBook;

typedef struct {
    const char *name;                  /* nombre de la serie (texto) */
    const char *cat, *val;             /* barras: rangos de categorias y valores */
    const char *xv, *yv;               /* dispersion: rangos X e Y */
    unsigned rgb;                      /* color 0xRRGGBB */
    int mode;                          /* barras: 1 = invisible. dispersion: 0 puntos, 1 linea, 2 rombo grande */
} XSer;

XBook  *xb_new(void);
XSheet *xb_sheet(XBook *b, const char *name);
void xs_num(XSheet *s, int r, int c, double v, int style);
void xs_str(XSheet *s, int r, int c, const char *t, int style);
void xs_width(XSheet *s, int c, double w);
void xs_merge(XSheet *s, int r1, int c1, int r2, int c2);
void xs_cf_cellis(XSheet *s, const char *sqref, int valor, int dxf);
void xs_cf_colorscale(XSheet *s, const char *sqref);
void xs_cf_databar(XSheet *s, const char *sqref, unsigned rgb);
void xs_chart(XSheet *s, char *xml, int c1, int r1, int c2, int r2);   /* toma posesion de xml */
char *xc_bar(const char *titulo, const char *xt, const char *yt, int horizontal,
             int apilado, int leyenda, int ocultar_leyenda0, int n, const XSer *ser);
char *xc_scatter(const char *titulo, const char *xt, const char *yt, int n, const XSer *ser);
void xl_colname(int c, char *out);
int  xb_save(XBook *b, const char *ruta);

#endif
