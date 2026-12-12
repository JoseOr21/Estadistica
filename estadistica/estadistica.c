#include <stdlib.h>
#include <math.h>
#include "estadistica.h"

#define MAX_K 10

/* 
   AUXILIAR: ordenar una copia del arreglo (usa qsort)
   Lo usan la mediana, los percentiles y la caja y bigote
*/
static int comparar(const void *p, const void *q) {
    double a = *(const double *)p, b = *(const double *)q;
    return (a > b) - (a < b);
}

static double *copia_ordenada(const double *a, int n) {
    double *s = (double *)malloc(n * sizeof(double));
    if (s == NULL) return NULL;
    for (int i = 0; i < n; i++) s[i] = a[i];
    qsort(s, n, sizeof(double), comparar);
    return s;
}

/* 
   BLOQUE 1: MEDIA
   Suma de los datos entre n.
*/
EST_API double est_media(const double *a, int n) {
    double suma = 0;
    for (int i = 0; i < n; i++) suma += a[i];
    return suma / n;
}

/* 
   BLOQUE 2: MEDIANA
   Dato de en medio (o promedio de los dos de en medio).
*/
EST_API double est_mediana(const double *a, int n) {
    double *s = copia_ordenada(a, n);
    if (s == NULL) return NAN;
    double r = (n % 2 == 1) ? s[n / 2] : (s[n / 2 - 1] + s[n / 2]) / 2.0;
    free(s);
    return r;
}

/*
   BLOQUE 3: MODA
   Cuenta repeticiones; escribe en "salida" los valores que mas
   se repiten. Devuelve cuantas modas hay (0 si nada se repite).
*/
EST_API int est_moda(const double *a, int n, double *salida, int max_salida) {
    int maximo = 0;
    for (int i = 0; i < n; i++) {
        int c = 0;
        for (int j = 0; j < n; j++) if (a[i] == a[j]) c++;
        if (c > maximo) maximo = c;
    }
    if (maximo <= 1) return 0;

    int modas = 0;
    for (int i = 0; i < n; i++) {
        int c = 0, repetido = 0;
        for (int j = 0; j < n; j++) if (a[i] == a[j]) c++;
        for (int j = 0; j < i; j++) if (a[j] == a[i]) repetido = 1;
        if (c == maximo && !repetido) {
            if (modas < max_salida) salida[modas] = a[i];
            modas++;
        }
    }
    return modas;
}

/*
   BLOQUE 4: VARIANZA Y DESVIACION ESTANDAR (muestral, n-1)
*/
EST_API double est_varianza(const double *a, int n) {
    double m = est_media(a, n), suma = 0;
    for (int i = 0; i < n; i++) suma += (a[i] - m) * (a[i] - m);
    return suma / (n - 1);
}

EST_API double est_desviacion(const double *a, int n) {
    return sqrt(est_varianza(a, n));
}

/*
   BLOQUE 5: COVARIANZA
*/
EST_API double est_covarianza(const double *a, const double *b, int n) {
    double ma = est_media(a, n), mb = est_media(b, n), suma = 0;
    for (int i = 0; i < n; i++) suma += (a[i] - ma) * (b[i] - mb);
    return suma / (n - 1);
}

/*
   BLOQUE 6: CORRELACION Y MATRIZ DE CORRELACION
*/
EST_API double est_correlacion(const double *a, const double *b, int n) {
    return est_covarianza(a, b, n) / (est_desviacion(a, n) * est_desviacion(b, n));
}

EST_API void est_matriz_correlacion(const double *datos, int nvars, int n, double *salida) {
    for (int i = 0; i < nvars; i++)
        for (int j = 0; j < nvars; j++)
            salida[i * nvars + j] = est_correlacion(datos + i * n, datos + j * n, n);
}

/*
   BLOQUE 7: PERCENTILES, CUARTILES Y DECILES
   Interpolacion lineal entre dos datos ordenados.
*/
EST_API double est_percentil(const double *a, int n, double p) {
    double *s = copia_ordenada(a, n);
    if (s == NULL) return NAN;
    double pos = (p / 100.0) * (n - 1);
    int i = (int)floor(pos);
    double r = (i >= n - 1) ? s[n - 1] : s[i] + (pos - i) * (s[i + 1] - s[i]);
    free(s);
    return r;
}

EST_API double est_cuartil(const double *a, int n, int k) { return est_percentil(a, n, 25.0 * k); }
EST_API double est_decil(const double *a, int n, int k)   { return est_percentil(a, n, 10.0 * k); }

/*
   BLOQUE 8: HISTOGRAMA
   Divide [min, max] en "bins" intervalos y cuenta los datos.
*/
EST_API void est_histograma(const double *a, int n, int bins, int *conteos, double *limites) {
    double min = a[0], max = a[0];
    for (int i = 1; i < n; i++) {
        if (a[i] < min) min = a[i];
        if (a[i] > max) max = a[i];
    }
    double ancho = (max - min) / bins;

    for (int b = 0; b <= bins; b++) limites[b] = min + b * ancho;
    for (int b = 0; b < bins; b++) conteos[b] = 0;

    for (int i = 0; i < n; i++) {
        int b = (ancho > 0) ? (int)((a[i] - min) / ancho) : 0;
        if (b >= bins) b = bins - 1;      /* el maximo cae en el ultimo intervalo */
        conteos[b]++;
    }
}

/*
   BLOQUE 9: AJUSTE LINEAL (minimos cuadrados)
   y = ordenada + pendiente * x
*/
EST_API void est_ajuste_lineal(const double *x, const double *y, int n,
                               double *ordenada, double *pendiente, double *r2) {
    double b = est_covarianza(x, y, n) / est_varianza(x, n);
    double r = est_correlacion(x, y, n);
    *pendiente = b;
    *ordenada = est_media(y, n) - b * est_media(x, n);
    *r2 = r * r;
}

/*
   BLOQUE 10: CAJA Y BIGOTE
   Atipicos: fuera de [Q1 - 1.5 IQR, Q3 + 1.5 IQR].
   Los bigotes llegan al dato mas lejano que no es atipico.
*/
EST_API void est_caja(const double *a, int n, double *salida) {
    double *s = copia_ordenada(a, n);
    if (s == NULL) return;
    double q1 = est_percentil(a, n, 25);
    double q2 = est_percentil(a, n, 50);
    double q3 = est_percentil(a, n, 75);
    double iqr = q3 - q1;
    double inf = q1 - 1.5 * iqr, sup = q3 + 1.5 * iqr;

    double bmin = s[0], bmax = s[n - 1];
    for (int i = 0; i < n; i++)      if (s[i] >= inf) { bmin = s[i]; break; }
    for (int i = n - 1; i >= 0; i--) if (s[i] <= sup) { bmax = s[i]; break; }

    salida[0] = s[0];  salida[1] = q1;  salida[2] = q2;  salida[3] = q3;  salida[4] = s[n - 1];
    salida[5] = bmin;  salida[6] = bmax; salida[7] = inf; salida[8] = sup;
    free(s);
}

/*
   BLOQUE 11: CLUSTERS (k-means)
   1. Estandariza x e y (para que pesen igual).
   2. Centros iniciales: el primero es el punto con menor x; los
      demas son el punto mas lejano a los centros ya elegidos.
   3. Asigna cada punto al centro mas cercano y recalcula centros.
   4. Se repite hasta que nada cambie (maximo 100 veces).
   Los centros se regresan en unidades originales.
*/
EST_API int est_clusters(const double *x, const double *y, int n, int k,
                         int *grupo, double *cx, double *cy) {
    if (k < 1) k = 1;
    if (k > MAX_K) k = MAX_K;
    if (k > n) k = n;

    double mx = est_media(x, n), my = est_media(y, n);
    double sx = est_desviacion(x, n), sy = est_desviacion(y, n);
    if (sx == 0) sx = 1;
    if (sy == 0) sy = 1;

    double *zx = (double *)malloc(n * sizeof(double));
    double *zy = (double *)malloc(n * sizeof(double));
    if (zx == NULL || zy == NULL) { free(zx); free(zy); return -1; }
    for (int i = 0; i < n; i++) { zx[i] = (x[i] - mx) / sx; zy[i] = (y[i] - my) / sy; }

    double ccx[MAX_K], ccy[MAX_K];

    /* centros iniciales */
    int primero = 0;
    for (int i = 0; i < n; i++) if (zx[i] < zx[primero]) primero = i;
    ccx[0] = zx[primero]; ccy[0] = zy[primero];
    for (int c = 1; c < k; c++) {
        int mejor = 0;
        double mejor_d = -1;
        for (int i = 0; i < n; i++) {
            double dmin = 1e300;
            for (int j = 0; j < c; j++) {
                double d = (zx[i] - ccx[j]) * (zx[i] - ccx[j]) + (zy[i] - ccy[j]) * (zy[i] - ccy[j]);
                if (d < dmin) dmin = d;
            }
            if (dmin > mejor_d) { mejor_d = dmin; mejor = i; }
        }
        ccx[c] = zx[mejor]; ccy[c] = zy[mejor];
    }

    int iter;
    for (iter = 1; iter <= 100; iter++) {
        int cambio = 0;

        for (int i = 0; i < n; i++) {
            int mejor = 0;
            double mejor_d = 1e300;
            for (int c = 0; c < k; c++) {
                double d = (zx[i] - ccx[c]) * (zx[i] - ccx[c]) + (zy[i] - ccy[c]) * (zy[i] - ccy[c]);
                if (d < mejor_d) { mejor_d = d; mejor = c; }
            }
            if (iter == 1 || grupo[i] != mejor) cambio = 1;
            grupo[i] = mejor;
        }

        for (int c = 0; c < k; c++) {
            double sumx = 0, sumy = 0;
            int cuenta = 0;
            for (int i = 0; i < n; i++)
                if (grupo[i] == c) { sumx += zx[i]; sumy += zy[i]; cuenta++; }
            if (cuenta > 0) { ccx[c] = sumx / cuenta; ccy[c] = sumy / cuenta; }
        }
        if (!cambio) break;
    }

    for (int c = 0; c < k; c++) { cx[c] = ccx[c] * sx + mx; cy[c] = ccy[c] * sy + my; }
    free(zx); free(zy);
    return iter;
}
