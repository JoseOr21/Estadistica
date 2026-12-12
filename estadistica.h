/* estadistica.h - Declaraciones de la libreria de estadistica descriptiva */
#ifndef ESTADISTICA_H
#define ESTADISTICA_H

#ifdef _WIN32
  #ifdef EST_BUILD_DLL
    #define EST_API __declspec(dllexport)
  #else
    #define EST_API
  #endif
#else
  #define EST_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

EST_API double est_media(const double *a, int n);
EST_API double est_mediana(const double *a, int n);
EST_API int    est_moda(const double *a, int n, double *salida, int max_salida);
EST_API double est_varianza(const double *a, int n);
EST_API double est_desviacion(const double *a, int n);
EST_API double est_covarianza(const double *a, const double *b, int n);
EST_API double est_correlacion(const double *a, const double *b, int n);
EST_API void   est_matriz_correlacion(const double *datos, int nvars, int n, double *salida);
EST_API double est_percentil(const double *a, int n, double p);
EST_API double est_cuartil(const double *a, int n, int k);
EST_API double est_decil(const double *a, int n, int k);
EST_API void   est_histograma(const double *a, int n, int bins, int *conteos, double *limites);
EST_API void   est_ajuste_lineal(const double *x, const double *y, int n,
                                 double *ordenada, double *pendiente, double *r2);
EST_API void   est_caja(const double *a, int n, double *salida);
EST_API int    est_clusters(const double *x, const double *y, int n, int k,
                            int *grupo, double *cx, double *cy);

#ifdef __cplusplus
}
#endif
#endif
