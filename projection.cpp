#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <cmath>
#include <atomic>
#include "projection.hpp"
#include "errors.hpp"

unsigned long long (*encode_index)(unsigned int wx, unsigned int wy) = NULL;
void (*decode_index)(unsigned long long index, unsigned *wx, unsigned *wy) = NULL;

struct projection projections[] = {
	{"EPSG:4326", lonlat2tile, tile2lonlat, "urn:ogc:def:crs:OGC:1.3:CRS84", true},
	{"EPSG:3857", epsg3857totile, tiletoepsg3857, "urn:ogc:def:crs:EPSG::3857", true},
	{"EPSG:3067", epsg3067totile, tiletoepsg3067, "urn:ogc:def:crs:EPSG::3067", false},
	{NULL, NULL, NULL, NULL, false},
};

struct projection *projection = &projections[0];
bool projection_was_explicitly_set = false;

// http://wiki.openstreetmap.org/wiki/Slippy_map_tilenames
void lonlat2tile(double lon, double lat, int zoom, long long *x, long long *y) {
	// Place infinite and NaN coordinates off the edge of the Mercator plane

	int lat_class = std::fpclassify(lat);
	int lon_class = std::fpclassify(lon);
	bool bad_lon = false;

	if (lat_class == FP_INFINITE || lat_class == FP_NAN) {
		lat = 89.9;
	}
	if (lon_class == FP_INFINITE || lon_class == FP_NAN) {
		// Keep these far enough from the plane that they don't get
		// moved back into it by 360-degree offsetting

		lon = 720;
		bad_lon = true;
	}

	// Must limit latitude somewhere to prevent overflow.
	// 89.9 degrees latitude is 0.621 worlds beyond the edge of the flat earth,
	// hopefully far enough out that there are few expectations about the shape.
	if (lat < -89.9) {
		lat = -89.9;
	}
	if (lat > 89.9) {
		lat = 89.9;
	}

	if (lon < -360 && !bad_lon) {
		lon = -360;
	}
	if (lon > 360 && !bad_lon) {
		lon = 360;
	}

	double lat_rad = lat * M_PI / 180;
	unsigned long long n = 1LL << zoom;

	long long llx = std::round(n * ((lon + 180) / 360));
	long long lly = std::round(n * (1 - (log(tan(lat_rad) + 1 / cos(lat_rad)) / M_PI)) / 2);

	*x = llx;
	*y = lly;
}

// http://wiki.openstreetmap.org/wiki/Slippy_map_tilenames
void tile2lonlat(long long x, long long y, int zoom, double *lon, double *lat) {
	unsigned long long n = 1LL << zoom;
	*lon = 360.0 * x / n - 180.0;
	*lat = atan(sinh(M_PI * (1 - 2.0 * y / n))) * 180.0 / M_PI;
}

void epsg3857totile(double ix, double iy, int zoom, long long *x, long long *y) {
	// Place infinite and NaN coordinates off the edge of the Mercator plane

	int iy_class = std::fpclassify(iy);
	int ix_class = std::fpclassify(ix);

	if (iy_class == FP_INFINITE || iy_class == FP_NAN) {
		iy = 40000000.0;
	}
	if (ix_class == FP_INFINITE || ix_class == FP_NAN) {
		ix = 40000000.0;
	}

	*x = std::round(ix * (1LL << 31) / 6378137.0 / M_PI + (1LL << 31));
	*y = std::round(((1LL << 32) - 1) - (iy * (1LL << 31) / 6378137.0 / M_PI + (1LL << 31)));

	if (zoom != 0) {
		*x = std::round((double) *x / (1LL << (32 - zoom)));
		*y = std::round((double) *y / (1LL << (32 - zoom)));
	}
}

void tiletoepsg3857(long long ix, long long iy, int zoom, double *ox, double *oy) {
	if (zoom != 0) {
		ix <<= (32 - zoom);
		iy <<= (32 - zoom);
	}

	*ox = (ix - (1LL << 31)) * M_PI * 6378137.0 / (1LL << 31);
	*oy = ((1LL << 32) - 1 - iy - (1LL << 31)) * M_PI * 6378137.0 / (1LL << 31);
}

void epsg3067totile(double ix, double iy, int zoom, long long *x, long long *y) {
	constexpr double origin_x = -548576.0;
	constexpr double origin_y = 8388608.0;
	constexpr double tile_dimension = 2097152.0;
	constexpr long double world = 4294967296.0L;

	if (std::isnan(ix) || std::isinf(ix)) {
		ix = origin_x + 2 * tile_dimension;
	}
	if (std::isnan(iy) || std::isinf(iy)) {
		iy = origin_y - 2 * tile_dimension;
	}

	long double world_x = ((long double) ix - origin_x) * world / tile_dimension;
	long double world_y = (origin_y - (long double) iy) * world / tile_dimension;
	if (zoom != 32) {
		world_x /= 1ULL << (32 - zoom);
		world_y /= 1ULL << (32 - zoom);
	}
	*x = std::llround(world_x);
	*y = std::llround(world_y);
}

void tiletoepsg3067(long long ix, long long iy, int zoom, double *ox, double *oy) {
	constexpr double origin_x = -548576.0;
	constexpr double origin_y = 8388608.0;
	constexpr double tile_dimension = 2097152.0;
	long double world_x = ix;
	long double world_y = iy;
	if (zoom != 32) {
		world_x *= 1ULL << (32 - zoom);
		world_y *= 1ULL << (32 - zoom);
	}
	*ox = (double) (origin_x + world_x * tile_dimension / 4294967296.0L);
	*oy = (double) (origin_y - world_y * tile_dimension / 4294967296.0L);
}

void epsg3067tolonlat(double x, double y, double *lon, double *lat) {
	constexpr double a = 6378137.0;
	constexpr double flattening = 1.0 / 298.257222101;
	constexpr double e2 = flattening * (2.0 - flattening);
	constexpr double e4 = e2 * e2;
	constexpr double e6 = e4 * e2;
	constexpr double ep2 = e2 / (1.0 - e2);
	constexpr double k0 = 0.9996;
	constexpr double lon0 = 27.0 * M_PI / 180.0;
	constexpr double false_easting = 500000.0;

	double e1 = (1.0 - std::sqrt(1.0 - e2)) / (1.0 + std::sqrt(1.0 - e2));
	double mu = (y / k0) / (a * (1.0 - e2 / 4.0 - 3.0 * e4 / 64.0 - 5.0 * e6 / 256.0));
	double phi1 = mu + (3.0 * e1 / 2.0 - 27.0 * std::pow(e1, 3) / 32.0) * std::sin(2.0 * mu) +
	              (21.0 * std::pow(e1, 2) / 16.0 - 55.0 * std::pow(e1, 4) / 32.0) * std::sin(4.0 * mu) +
	              151.0 * std::pow(e1, 3) / 96.0 * std::sin(6.0 * mu) +
	              1097.0 * std::pow(e1, 4) / 512.0 * std::sin(8.0 * mu);

	double sin_phi1 = std::sin(phi1);
	double cos_phi1 = std::cos(phi1);
	double tan_phi1 = std::tan(phi1);
	double n1 = a / std::sqrt(1.0 - e2 * sin_phi1 * sin_phi1);
	double t1 = tan_phi1 * tan_phi1;
	double c1 = ep2 * cos_phi1 * cos_phi1;
	double r1 = a * (1.0 - e2) / std::pow(1.0 - e2 * sin_phi1 * sin_phi1, 1.5);
	double d = (x - false_easting) / (n1 * k0);

	double phi = phi1 - (n1 * tan_phi1 / r1) *
	                   (d * d / 2.0 -
	                    (5.0 + 3.0 * t1 + 10.0 * c1 - 4.0 * c1 * c1 - 9.0 * ep2) * std::pow(d, 4) / 24.0 +
	                    (61.0 + 90.0 * t1 + 298.0 * c1 + 45.0 * t1 * t1 - 252.0 * ep2 - 3.0 * c1 * c1) * std::pow(d, 6) / 720.0);
	double lambda = lon0 + (d - (1.0 + 2.0 * t1 + c1) * std::pow(d, 3) / 6.0 +
	                        (5.0 - 2.0 * c1 + 28.0 * t1 - 3.0 * c1 * c1 + 8.0 * ep2 + 24.0 * t1 * t1) * std::pow(d, 5) / 120.0) /
	                           cos_phi1;

	*lon = lambda * 180.0 / M_PI;
	*lat = phi * 180.0 / M_PI;
}

void tile2lonlat_for_projection(long long x, long long y, int zoom, double *lon, double *lat) {
	if (strcmp(projection->name, "EPSG:3067") != 0) {
		tile2lonlat(x, y, zoom, lon, lat);
		return;
	}

	double projected_x, projected_y;
	tiletoepsg3067(x, y, zoom, &projected_x, &projected_y);
	epsg3067tolonlat(projected_x, projected_y, lon, lat);
}


// https://en.wikipedia.org/wiki/Hilbert_curve

void hilbert_rot(unsigned long long n, unsigned *x, unsigned *y, unsigned long long rx, unsigned long long ry) {
	if (ry == 0) {
		if (rx == 1) {
			*x = n - 1 - *x;
			*y = n - 1 - *y;
		}

		unsigned t = *x;
		*x = *y;
		*y = t;
	}
}

unsigned long long hilbert_xy2d(unsigned long long n, unsigned x, unsigned y) {
	unsigned long long d = 0;
	unsigned long long rx, ry;

	for (unsigned long long s = n / 2; s > 0; s /= 2) {
		rx = (x & s) != 0;
		ry = (y & s) != 0;

		d += s * s * ((3 * rx) ^ ry);
		hilbert_rot(s, &x, &y, rx, ry);
	}

	return d;
}

void hilbert_d2xy(unsigned long long n, unsigned long long d, unsigned *x, unsigned *y) {
	unsigned long long rx, ry;
	unsigned long long t = d;

	*x = *y = 0;
	for (unsigned long long s = 1; s < n; s *= 2) {
		rx = 1 & (t / 2);
		ry = 1 & (t ^ rx);
		hilbert_rot(s, x, y, rx, ry);
		*x += s * rx;
		*y += s * ry;
		t /= 4;
	}
}

unsigned long long encode_hilbert(unsigned int wx, unsigned int wy) {
	return hilbert_xy2d(1LL << 32, wx, wy);
}

void decode_hilbert(unsigned long long index, unsigned *wx, unsigned *wy) {
	hilbert_d2xy(1LL << 32, index, wx, wy);
}

unsigned long long encode_quadkey(unsigned int wx, unsigned int wy) {
	unsigned long long out = 0;

	int i;
	for (i = 0; i < 32; i++) {
		unsigned long long v = ((wx >> (32 - (i + 1))) & 1) << 1;
		v |= (wy >> (32 - (i + 1))) & 1;
		v = v << (64 - 2 * (i + 1));

		out |= v;
	}

	return out;
}

static std::atomic<unsigned char> decodex[256];
static std::atomic<unsigned char> decodey[256];

void decode_quadkey(unsigned long long index, unsigned *wx, unsigned *wy) {
	static std::atomic<int> initialized(0);
	if (!initialized) {
		for (size_t ix = 0; ix < 256; ix++) {
			size_t xx = 0, yy = 0;

			for (size_t i = 0; i < 32; i++) {
				xx |= ((ix >> (64 - 2 * (i + 1) + 1)) & 1) << (32 - (i + 1));
				yy |= ((ix >> (64 - 2 * (i + 1) + 0)) & 1) << (32 - (i + 1));
			}

			decodex[ix] = xx;
			decodey[ix] = yy;
		}

		initialized = 1;
	}

	*wx = *wy = 0;

	for (size_t i = 0; i < 8; i++) {
		*wx |= ((unsigned) decodex[(index >> (8 * i)) & 0xFF]) << (4 * i);
		*wy |= ((unsigned) decodey[(index >> (8 * i)) & 0xFF]) << (4 * i);
	}
}

void set_projection_from_crs_if_unset(const char *crs) {
	if (projection_was_explicitly_set || projection != projections || crs == NULL) {
		return;
	}

	for (struct projection *p = projections; p->name != NULL; p++) {
		if (strcmp(p->name, crs) == 0 || strcmp(p->alias, crs) == 0) {
			projection = p;
			return;
		}
	}
}

void set_projection_or_exit(const char *optarg) {
	struct projection *p;
	for (p = projections; p->name != NULL; p++) {
		if (strcmp(p->name, optarg) == 0) {
			projection = p;
			projection_was_explicitly_set = true;
			break;
		}
		if (strcmp(p->alias, optarg) == 0) {
			projection = p;
			projection_was_explicitly_set = true;
			break;
		}
	}
	if (p->name == NULL) {
		fprintf(stderr, "Unknown projection (-s): %s\n", optarg);
		exit(EXIT_ARGS);
	}
}

unsigned long long encode_vertex(unsigned int wx, unsigned int wy) {
	return (((unsigned long long) wx) << 32) | wy;
}
