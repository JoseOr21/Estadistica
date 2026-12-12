/*
 Uso:  estadistica datos.txt resultados.xlsx [k_clusters] [bins]
   k_clusters : numero de grupos (por defecto 3)
   bins       : intervalos del histograma (por defecto: regla de Sturges)
 
  Formato del archivo de datos:
   - Una columna por variable, una fila por observacion.
   - Separadores: espacios, tabuladores, comas o punto y coma.
   - La primera linea puede ser un encabezado con los nombres.
   - Las dos primeras columnas (X e Y) se usan para ajuste, grafico XY
      y clusters. Si solo hay una columna, esas partes se omiten.
 */
 #include <stdio.h>
 #include <stdlib.h>
 #include <string.h>
 #include <math.h>
 #include "estadistica.h"
 #include "xlsx.h"
 
 #define MAXC 32
 #define SEP " ,;\t\r\n"
 #define LINEA 8192
 
 static int ncols = 0, n = 0;
 static char nombres[MAXC][64];
 static double *col[MAXC];         
 
 /* lectura  */
 static int es_numero(const char *t) {
     char *fin;
     strtod(t, &fin);
     return fin != t && *fin == '\0';
 }
 
 static int leer_datos(const char *ruta) {
     FILE *f = fopen(ruta, "r");
     if (!f) { printf("No se pudo abrir '%s'\n", ruta); return 0; }
 
     char linea[LINEA];
     double *fila = NULL;                 /* arreglo por filas  */
     int cap = 0, hay_encabezado = 0, primera = 1, nl = 0;
 
     while (fgets(linea, LINEA, f)) {
         nl++;
         char copia[LINEA];
         strcpy(copia, linea);
         char *tok[MAXC + 1];
         int nt = 0;
         for (char *t = strtok(copia, SEP); t && nt <= MAXC; t = strtok(NULL, SEP)) tok[nt++] = t;
         if (nt == 0) continue;                       /* linea vacia */
         if (nt > MAXC) { printf("Demasiadas columnas (maximo %d)\n", MAXC); fclose(f); return 0; }
 
         if (primera) {
             primera = 0;
             ncols = nt;
             if (!es_numero(tok[0])) {                /* encabezado */
                 hay_encabezado = 1;
                 for (int j = 0; j < nt; j++) { strncpy(nombres[j], tok[j], 63); nombres[j][63] = 0; }
                 continue;
             }
             for (int j = 0; j < nt; j++) sprintf(nombres[j], "Var%d", j + 1);
         }
         if (nt != ncols) { printf("Linea %d: tiene %d columnas y se esperaban %d\n", nl, nt, ncols); fclose(f); return 0; }
         for (int j = 0; j < nt; j++)
             if (!es_numero(tok[j])) { printf("Linea %d: '%s' no es un numero\n", nl, tok[j]); fclose(f); return 0; }
 
         if (n >= cap) {
             cap = cap ? cap * 2 : 64;
             fila = (double *)realloc(fila, (size_t)cap * ncols * sizeof(double));
             if (!fila) { printf("Sin memoria\n"); fclose(f); return 0; }
         }
         for (int j = 0; j < nt; j++) fila[(size_t)n * ncols + j] = atof(tok[j]);
         n++;
     }
     fclose(f);
     (void)hay_encabezado;
     if (n < 2 || ncols < 1) { printf("Se necesitan al menos 2 observaciones.\n"); free(fila); return 0; }
 
     for (int j = 0; j < ncols; j++) {
         col[j] = (double *)malloc(n * sizeof(double));
         for (int i = 0; i < n; i++) col[j][i] = fila[(size_t)i * ncols + j];
     }
     free(fila);
     return 1;
 }
 
 /* ---------- salida en Excel (.xlsx) ---------- */
 static const unsigned CL_DARK[10] = {0xE06666, 0x6AA84F, 0xF1C232, 0x3D85C6, 0x8E5BC0, 0xE69138, 0x45B0A8, 0x7F7F7F, 0xBF9000, 0x674EA7};
 
 static void rf(char *o, const char *hoja, int r1, int c1, int r2, int c2) {
     char a[8], b[8];
     xl_colname(c1, a); xl_colname(c2, b);
     sprintf(o, "'%s'!$%s$%d:$%s$%d", hoja, a, r1 + 1, b, r2 + 1);
 }
 static void sq(char *o, int r1, int c1, int r2, int c2) {
     char a[8], b[8];
     xl_colname(c1, a); xl_colname(c2, b);
     sprintf(o, "%s%d:%s%d", a, r1 + 1, b, r2 + 1);
 }
 static void titulo(XSheet *s, int sec, int c2, const char *t) {
     xs_str(s, 0, 0, t, XS(sec, X_TITLE));
     for (int c = 1; c <= c2; c++) xs_str(s, 0, c, "", XS(sec, X_TITLE));
     xs_merge(s, 0, 0, 0, c2);
 }
 
 static int escribir_xlsx(const char *ruta, const char *datos, int k, int bins) {
     XBook *wb = xb_new();
     char t[512], ra[200], rb[200], rc[200];
 
     /* ===== Resumen ===== */
     XSheet *s = xb_sheet(wb, "Resumen");
     sprintf(t, "Resumen estadístico  |  %s  |  n = %d", datos, n);
     titulo(s, 0, 6, t);
     const char *enc1[7] = {"Variable", "Media", "Mediana", "Moda", "Varianza", "Desv. estándar", "n"};
     const int sec1[7] = {0, 0, 1, 2, 3, 4, 0};
     for (int c = 0; c < 7; c++) { xs_str(s, 2, c, enc1[c], XS(sec1[c], X_HEAD)); xs_width(s, c, c == 0 ? 18 : (c == 3 ? 26 : 16)); }
     for (int j = 0; j < ncols; j++) {
         int r = 3 + j, alt = j % 2;
         double modas[64];
         int nm = est_moda(col[j], n, modas, 64);
         xs_str(s, r, 0, nombres[j], XS(0, X_LABEL));
         xs_num(s, r, 1, est_media(col[j], n), XS(0, X_NUM + alt));
         xs_num(s, r, 2, est_mediana(col[j], n), XS(1, X_NUM + alt));
         char mt[512] = "";
         if (nm == 0) strcpy(mt, "no hay moda");
         else for (int m = 0; m < nm && m < 20; m++) { char u[40]; sprintf(u, "%s%.4g", m ? ", " : "", modas[m]); strcat(mt, u); }
         xs_str(s, r, 3, mt, XS(2, X_TXT + alt));
         xs_num(s, r, 4, est_varianza(col[j], n), XS(3, X_NUM + alt));
         xs_num(s, r, 5, est_desviacion(col[j], n), XS(4, X_NUM + alt));
         xs_num(s, r, 6, n, XS(0, X_INT + alt));
     }
     xs_str(s, 4 + ncols, 0, "Varianza y desviación estándar muestrales (n - 1).", 0);
 
     /* ===== Percentiles ===== */
     s = xb_sheet(wb, "Percentiles");
     titulo(s, 6, 12, "Cuartiles y deciles (interpolación lineal)");
     xs_str(s, 2, 0, "Variable", XS(6, X_HEAD)); xs_width(s, 0, 18);
     for (int q = 1; q <= 3; q++) { sprintf(t, "Q%d", q); xs_str(s, 2, q, t, XS(6, X_HEAD)); xs_width(s, q, 11); }
     for (int d = 1; d <= 9; d++) { sprintf(t, "D%d", d); xs_str(s, 2, 3 + d, t, XS(1, X_HEAD)); xs_width(s, 3 + d, 11); }
     for (int j = 0; j < ncols; j++) {
         int r = 3 + j, alt = j % 2;
         xs_str(s, r, 0, nombres[j], XS(6, X_LABEL));
         for (int q = 1; q <= 3; q++) xs_num(s, r, q, est_cuartil(col[j], n, q), XS(6, X_NUM + alt));
         for (int d = 1; d <= 9; d++) xs_num(s, r, 3 + d, est_decil(col[j], n, d), XS(1, X_NUM + alt));
     }
 
     /* ===== Histograma ===== */
     s = xb_sheet(wb, "Histograma");
     xs_width(s, 0, 24); xs_width(s, 1, 14); xs_width(s, 2, 14); xs_width(s, 3, 12);
     int r0 = 0, alto = bins + 4 > 20 ? bins + 4 : 20;
     for (int j = 0; j < ncols; j++) {
         int *cn = (int *)malloc(bins * sizeof(int));
         double *lm = (double *)malloc((bins + 1) * sizeof(double));
         est_histograma(col[j], n, bins, cn, lm);
         sprintf(t, "Histograma - %s (%d intervalos)", nombres[j], bins);
         xs_str(s, r0, 0, t, XS(2, X_TITLE));
         for (int c = 1; c <= 3; c++) xs_str(s, r0, c, "", XS(2, X_TITLE));
         xs_merge(s, r0, 0, r0, 3);
         const char *eh[4] = {"Intervalo", "Límite inferior", "Límite superior", "Frecuencia"};
         for (int c = 0; c < 4; c++) xs_str(s, r0 + 1, c, eh[c], XS(2, X_HEAD));
         for (int b = 0; b < bins; b++) {
             int r = r0 + 2 + b, alt = b % 2;
             sprintf(t, "[%.4g , %.4g%c", lm[b], lm[b + 1], b == bins - 1 ? ']' : ')');
             xs_str(s, r, 0, t, XS(2, X_LABEL));
             xs_num(s, r, 1, lm[b], XS(2, X_NUM + alt));
             xs_num(s, r, 2, lm[b + 1], XS(2, X_NUM + alt));
             xs_num(s, r, 3, cn[b], XS(2, X_INT + alt));
         }
         sq(ra, r0 + 2, 3, r0 + 1 + bins, 3);
         xs_cf_databar(s, ra, 0xED7D31);
         XSer se[1];
         rf(ra, "Histograma", r0 + 2, 0, r0 + 1 + bins, 0);
         rf(rb, "Histograma", r0 + 2, 3, r0 + 1 + bins, 3);
         se[0] = (XSer){"Frecuencia", ra, rb, NULL, NULL, 0xC55A11, 0};
         sprintf(t, "Histograma de %s", nombres[j]);
         xs_chart(s, xc_bar(t, "Intervalo", "Frecuencia", 0, 0, 0, 0, 1, se), 5, r0, 14, r0 + alto - 2);
         r0 += alto;
         free(cn); free(lm);
     }
 
     /* ===== Caja y bigote ===== */
     s = xb_sheet(wb, "Caja y Bigote");
     titulo(s, 3, 11, "Caja y bigote (atípicos fuera de Q1 - 1.5·RIC y Q3 + 1.5·RIC)");
     const char *ec[12] = {"Variable", "Mínimo", "Q1", "Mediana", "Q3", "Máximo", "Bigote inf.", "Bigote sup.", "Límite inf.", "Límite sup.", "N° atípicos", "Atípicos"};
     for (int c = 0; c < 12; c++) { xs_str(s, 2, c, ec[c], XS(3, X_HEAD)); xs_width(s, c, c == 0 ? 18 : (c == 11 ? 30 : 13)); }
     double cajas[32][9];
     for (int j = 0; j < ncols; j++) {
         int r = 3 + j, alt = j % 2;
         est_caja(col[j], n, cajas[j]);
         double *v = cajas[j];
         xs_str(s, r, 0, nombres[j], XS(3, X_LABEL));
         double ord[9] = {v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]};
         for (int c = 0; c < 9; c++) xs_num(s, r, 1 + c, ord[c], XS(3, X_NUM + alt));
         int na = 0; char lista[256] = "";
         for (int i = 0; i < n; i++) if (col[j][i] < v[7] || col[j][i] > v[8]) {
             na++;
             if (strlen(lista) < 200) { char u[40]; sprintf(u, "%s%.4g", lista[0] ? ", " : "", col[j][i]); strcat(lista, u); }
         }
         xs_num(s, r, 10, na, XS(3, X_INT + alt));
         xs_str(s, r, 11, na ? lista : "ninguno", XS(3, X_TXT + alt));
     }
     int h0 = 3 + ncols + 1;
     xs_str(s, h0, 0, "Datos auxiliares del gráfico", XS(3, X_TITLE));
     for (int c = 1; c <= 5; c++) xs_str(s, h0, c, "", XS(3, X_TITLE));
     xs_merge(s, h0, 0, h0, 5);
     const char *ea[6] = {"Variable", "Base (oculta)", "Bigote inferior", "Q1 a mediana", "Mediana a Q3", "Bigote superior"};
     for (int c = 0; c < 6; c++) xs_str(s, h0 + 1, c, ea[c], XS(3, X_HEAD));
     for (int j = 0; j < ncols; j++) {
         int r = h0 + 2 + j, alt = j % 2;
         double *v = cajas[j];
         xs_str(s, r, 0, nombres[j], XS(3, X_LABEL));
         xs_num(s, r, 1, v[5], XS(3, X_NUM + alt));
         xs_num(s, r, 2, v[1] - v[5], XS(3, X_NUM + alt));
         xs_num(s, r, 3, v[2] - v[1], XS(3, X_NUM + alt));
         xs_num(s, r, 4, v[3] - v[2], XS(3, X_NUM + alt));
         xs_num(s, r, 5, v[6] - v[3], XS(3, X_NUM + alt));
     }
     for (int j = 0; j < ncols; j++) {
         int r = h0 + 2 + j;
         XSer se[5];
         char nr[5][200], cr[200];
         rf(cr, "Caja y Bigote", r, 0, r, 0);
         for (int c = 0; c < 5; c++) rf(nr[c], "Caja y Bigote", r, 1 + c, r, 1 + c);
         se[0] = (XSer){"Base", cr, nr[0], NULL, NULL, 0, 1};
         se[1] = (XSer){"Bigote inferior", cr, nr[1], NULL, NULL, 0xA6A6A6, 0};
         se[2] = (XSer){"Q1 a mediana", cr, nr[2], NULL, NULL, 0x9DC3E6, 0};
         se[3] = (XSer){"Mediana a Q3", cr, nr[3], NULL, NULL, 0x2E75B6, 0};
         se[4] = (XSer){"Bigote superior", cr, nr[4], NULL, NULL, 0xA6A6A6, 0};
         sprintf(t, "Caja y bigote de %.60s", nombres[j]);
         int rr = h0 + 3 + ncols + j * 13;
         xs_chart(s, xc_bar(t, NULL, NULL, 1, 1, 1, 1, 5, se), 0, rr, 8, rr + 12);
     }
 
     if (ncols >= 2) {
         /* ===== Correlacion y covarianza ===== */
         s = xb_sheet(wb, "Correlacion");
         xs_width(s, 0, 20);
         for (int c = 1; c <= ncols; c++) xs_width(s, c, 15);
         titulo(s, 4, ncols, "Matriz de covarianza (muestral)");
         xs_str(s, 1, 0, "", XS(4, X_HEAD));
         for (int j = 0; j < ncols; j++) xs_str(s, 1, 1 + j, nombres[j], XS(4, X_HEAD));
         for (int i = 0; i < ncols; i++) {
             xs_str(s, 2 + i, 0, nombres[i], XS(4, X_LABEL));
             for (int j = 0; j < ncols; j++) xs_num(s, 2 + i, 1 + j, est_covarianza(col[i], col[j], n), XS(4, X_NUM + ((i + j) % 2)));
         }
         int p0 = 2 + ncols + 1;
         xs_str(s, p0, 0, "Correlación (Pearson) entre pares", XS(6, X_TITLE));
         xs_str(s, p0, 1, "", XS(6, X_TITLE)); xs_str(s, p0, 2, "", XS(6, X_TITLE));
         xs_merge(s, p0, 0, p0, 2);
         xs_str(s, p0 + 1, 0, "Variable X", XS(6, X_HEAD)); xs_str(s, p0 + 1, 1, "Variable Y", XS(6, X_HEAD)); xs_str(s, p0 + 1, 2, "r", XS(6, X_HEAD));
         int rp = p0 + 2, np = 0;
         for (int i = 0; i < ncols; i++)
             for (int j = i + 1; j < ncols; j++, np++) {
                 xs_str(s, rp + np, 0, nombres[i], XS(6, X_LABEL));
                 xs_str(s, rp + np, 1, nombres[j], XS(6, X_LABEL));
                 xs_num(s, rp + np, 2, est_correlacion(col[i], col[j], n), XS(6, X_NUM + (np % 2)));
             }
         if (np) { sq(ra, rp, 2, rp + np - 1, 2); xs_cf_colorscale(s, ra); }
         int m0 = rp + np + 1;
         xs_str(s, m0, 0, "Matriz de correlación", XS(3, X_TITLE));
         for (int c = 1; c <= ncols; c++) xs_str(s, m0, c, "", XS(3, X_TITLE));
         xs_merge(s, m0, 0, m0, ncols);
         xs_str(s, m0 + 1, 0, "", XS(3, X_HEAD));
         for (int j = 0; j < ncols; j++) xs_str(s, m0 + 1, 1 + j, nombres[j], XS(3, X_HEAD));
         double *todo = (double *)malloc((size_t)ncols * n * sizeof(double));
         for (int j = 0; j < ncols; j++) memcpy(todo + (size_t)j * n, col[j], n * sizeof(double));
         double *mc = (double *)malloc((size_t)ncols * ncols * sizeof(double));
         est_matriz_correlacion(todo, ncols, n, mc);
         for (int i = 0; i < ncols; i++) {
             xs_str(s, m0 + 2 + i, 0, nombres[i], XS(3, X_LABEL));
             for (int j = 0; j < ncols; j++) xs_num(s, m0 + 2 + i, 1 + j, mc[i * ncols + j], XS(3, X_NUM));
         }
         sq(ra, m0 + 2, 1, m0 + 1 + ncols, ncols);
         xs_cf_colorscale(s, ra);
         xs_str(s, m0 + 3 + ncols, 0, "Escala de color: rojo = correlación -1, blanco = 0, verde = +1.", 0);
         free(todo); free(mc);
 
         /* ===== Ajuste y XY ===== */
         s = xb_sheet(wb, "Ajuste y XY");
         titulo(s, 5, 3, "Ajuste de curvas (lineal, mínimos cuadrados) y gráfico XY");
         double b0, b1, r2;
         est_ajuste_lineal(col[0], col[1], n, &b0, &b1, &r2);
         xs_width(s, 0, 16); xs_width(s, 1, 28); xs_width(s, 2, 16); xs_width(s, 3, 16);
         xs_str(s, 2, 0, "Parámetro", XS(5, X_HEAD)); xs_str(s, 2, 1, "Valor", XS(5, X_HEAD));
         sprintf(t, "y = %.4f %c %.4f x", b0, b1 < 0 ? '-' : '+', fabs(b1));
         xs_str(s, 3, 0, "Ecuación", XS(5, X_LABEL));    xs_str(s, 3, 1, t, XS(5, X_TXT));
         xs_str(s, 4, 0, "Pendiente", XS(5, X_LABEL));   xs_num(s, 4, 1, b1, XS(5, X_NUMALT));
         xs_str(s, 5, 0, "Ordenada", XS(5, X_LABEL));    xs_num(s, 5, 1, b0, XS(5, X_NUM));
         xs_str(s, 6, 0, "R²", XS(5, X_LABEL));          xs_num(s, 6, 1, r2, XS(5, X_NUMALT));
         xs_str(s, 8, 0, "Dato", XS(5, X_HEAD));
         sprintf(t, "X (%s)", nombres[0]); xs_str(s, 8, 1, t, XS(5, X_HEAD));
         sprintf(t, "Y (%s)", nombres[1]); xs_str(s, 8, 2, t, XS(5, X_HEAD));
         xs_str(s, 8, 3, "Y ajustada", XS(5, X_HEAD));
         for (int i = 0; i < n; i++) {
             int alt = i % 2;
             xs_num(s, 9 + i, 0, i + 1, XS(5, X_INT + alt));
             xs_num(s, 9 + i, 1, col[0][i], XS(5, X_NUM + alt));
             xs_num(s, 9 + i, 2, col[1][i], XS(5, X_NUM + alt));
             xs_num(s, 9 + i, 3, b0 + b1 * col[0][i], XS(5, X_NUM + alt));
         }
         rf(ra, "Ajuste y XY", 9, 1, 8 + n, 1);
         rf(rb, "Ajuste y XY", 9, 2, 8 + n, 2);
         rf(rc, "Ajuste y XY", 9, 3, 8 + n, 3);
         XSer se2[2] = {{"Datos", NULL, NULL, ra, rb, 0x2E75B6, 0}, {"Recta de ajuste", NULL, NULL, ra, rc, 0xC00000, 1}};
         xs_chart(s, xc_scatter("Gráfico XY con recta de ajuste", nombres[0], nombres[1], 2, se2), 5, 1, 14, 22);
 
         /* ===== Clusters ===== */
         s = xb_sheet(wb, "Clusters");
         int kk = k > 10 ? 10 : (k > n ? n : k);
         int *grupo = (int *)calloc(n, sizeof(int));
         double cx[10], cy[10];
         int it = est_clusters(col[0], col[1], n, kk, grupo, cx, cy);
         sprintf(t, "Análisis de clusters (k-means, k = %d, %d iteraciones)", kk, it);
         titulo(s, 1, 3, t);
         xs_width(s, 0, 14); xs_width(s, 1, 16); xs_width(s, 2, 16); xs_width(s, 3, 14);
         const char *ecl[4] = {"Cluster", "Centro X", "Centro Y", "Puntos"};
         for (int c = 0; c < 4; c++) xs_str(s, 2, c, ecl[c], XS(1, X_HEAD));
         for (int c = 0; c < kk; c++) {
             int cuenta = 0;
             for (int i = 0; i < n; i++) if (grupo[i] == c) cuenta++;
             xs_num(s, 3 + c, 0, c + 1, XS(1, X_INT));
             xs_num(s, 3 + c, 1, cx[c], XS(1, X_NUM));
             xs_num(s, 3 + c, 2, cy[c], XS(1, X_NUM));
             xs_num(s, 3 + c, 3, cuenta, XS(1, X_INT));
         }
         sq(ra, 3, 0, 2 + kk, 0);
         for (int c = 0; c < kk; c++) xs_cf_cellis(s, ra, c + 1, c);
         int a0 = 3 + kk + 1;
         xs_str(s, a0, 0, "Cluster", XS(1, X_HEAD)); xs_str(s, a0, 1, "Dato", XS(1, X_HEAD));
         sprintf(t, "X (%s)", nombres[0]); xs_str(s, a0, 2, t, XS(1, X_HEAD));
         sprintf(t, "Y (%s)", nombres[1]); xs_str(s, a0, 3, t, XS(1, X_HEAD));
         int row = a0 + 1;
         XSer sc[11]; char refs[11][2][200]; int ns = 0;
         for (int c = 0; c < kk; c++) {
             int ini = row;
             for (int i = 0; i < n; i++) if (grupo[i] == c) {
                 xs_num(s, row, 0, c + 1, XS(1, X_INT));
                 xs_num(s, row, 1, i + 1, XS(1, X_INT));
                 xs_num(s, row, 2, col[0][i], XS(1, X_NUM));
                 xs_num(s, row, 3, col[1][i], XS(1, X_NUM));
                 row++;
             }
             if (row > ini) {
                 rf(refs[ns][0], "Clusters", ini, 2, row - 1, 2);
                 rf(refs[ns][1], "Clusters", ini, 3, row - 1, 3);
                 static char nom[10][16];
                 sprintf(nom[c], "Cluster %d", c + 1);
                 sc[ns] = (XSer){nom[c], NULL, NULL, refs[ns][0], refs[ns][1], CL_DARK[c], 0};
                 ns++;
             }
         }
         sq(ra, a0 + 1, 0, row - 1, 0);
         for (int c = 0; c < kk; c++) xs_cf_cellis(s, ra, c + 1, c);
         rf(refs[10][0], "Clusters", 3, 1, 2 + kk, 1);
         rf(refs[10][1], "Clusters", 3, 2, 2 + kk, 2);
         sc[ns++] = (XSer){"Centros", NULL, NULL, refs[10][0], refs[10][1], 0x000000, 2};
         xs_chart(s, xc_scatter("Clusters (k-means)", nombres[0], nombres[1], ns, sc), 5, 1, 14, 22);
         free(grupo);
     }
 
     /* ===== Datos ===== */
     s = xb_sheet(wb, "Datos");
     sprintf(t, "Datos originales (%s)", datos);
     titulo(s, 0, ncols, t);
     xs_str(s, 2, 0, "Dato", XS(0, X_HEAD)); xs_width(s, 0, 8);
     for (int j = 0; j < ncols; j++) { xs_str(s, 2, 1 + j, nombres[j], XS(0, X_HEAD)); xs_width(s, 1 + j, 16); }
     for (int i = 0; i < n; i++) {
         xs_num(s, 3 + i, 0, i + 1, XS(0, X_INT + (i % 2)));
         for (int j = 0; j < ncols; j++) xs_num(s, 3 + i, 1 + j, col[j][i], XS(0, X_NUM + (i % 2)));
     }
 
     return xb_save(wb, ruta);
 }
 
 /* ---------- programa ---------- */
 int main(int argc, char **argv) {
     if (argc < 3) {
         printf("Uso: %s datos.txt resultados.xlsx [k_clusters] [bins]\n", argv[0]);
         return 1;
     }
     size_t lr = strlen(argv[2]);
     if (lr <= 5 || strcmp(argv[2] + lr - 5, ".xlsx") != 0) {
         printf("El archivo de salida debe terminar en .xlsx (por ejemplo resultados.xlsx)\n");
         return 1;
     }
 
     if (!leer_datos(argv[1])) return 1;
 
     int k = (argc > 3) ? atoi(argv[3]) : 3;
     int bins = (argc > 4) ? atoi(argv[4]) : 0;
     if (bins <= 0) { bins = (int)ceil(log2((double)n)) + 1; if (bins > 30) bins = 30; if (bins < 1) bins = 1; }
     if (k < 1) k = 3;
 
     if (!escribir_xlsx(argv[2], argv[1], k, bins)) {
         printf("No se pudo crear '%s'\n", argv[2]);
         return 1;
     }
     printf("Listo: resultados guardados en '%s'\n", argv[2]);
 
     for (int j = 0; j < ncols; j++) free(col[j]);
     return 0;
 }