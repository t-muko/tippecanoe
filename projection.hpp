#ifndef PROJECTION_HPP
#define PROJECTION_HPP

void lonlat2tile(double lon, double lat, int zoom, long long *x, long long *y);
void epsg3857totile(double ix, double iy, int zoom, long long *x, long long *y);
void tile2lonlat(long long x, long long y, int zoom, double *lon, double *lat);
void tiletoepsg3857(long long x, long long y, int zoom, double *ox, double *oy);
void set_projection_or_exit(const char *optarg);
void epsg3067totile(double ix, double iy, int zoom, long long *x, long long *y);
void tiletoepsg3067(long long x, long long y, int zoom, double *ox, double *oy);
void tile2lonlat_for_projection(long long x, long long y, int zoom, double *lon, double *lat);
void epsg3067tolonlat(double x, double y, double *lon, double *lat);

struct projection {
	const char *name;
	void (*project)(double ix, double iy, int zoom, long long *ox, long long *oy);
	void (*unproject)(long long ix, long long iy, int zoom, double *ox, double *oy);
	const char *alias;
	bool wraps;
};

extern struct projection *projection;
extern bool projection_was_explicitly_set;
void set_projection_from_crs_if_unset(const char *crs);
extern struct projection projections[];

extern unsigned long long (*encode_index)(unsigned int wx, unsigned int wy);
extern void (*decode_index)(unsigned long long index, unsigned *wx, unsigned *wy);

unsigned long long encode_quadkey(unsigned int wx, unsigned int wy);
void decode_quadkey(unsigned long long index, unsigned *wx, unsigned *wy);

unsigned long long encode_hilbert(unsigned int wx, unsigned int wy);
void decode_hilbert(unsigned long long index, unsigned *wx, unsigned *wy);

unsigned long long encode_vertex(unsigned int wx, unsigned int wy);

#endif
