/* Writes what is on a PaperPlane handheld's screen to standard output, as "<width> <height> <format> <pitch>\n" and the raw picture.
 * It only reads: device-grab
 * With a number of seconds it counts frames in place of that: device-grab <seconds> prints how long each stayed up. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static int count(int fd, uint32_t id, double seconds)
{
	int frames = 0, late = 0;
	double start = now(), last = 0, worst = 0;
	uint32_t shown = 0;
	while (now() - start < seconds * 1e3) {
		drmModePlane *plane = drmModeGetPlane(fd, id);
		if (plane && plane->fb_id != shown) {
			double t = now();
			if (last) {
				frames++;
				if (t - last > worst) worst = t - last;
				if (t - last > 25) late++; /* a refresh of 60 Hz was missed */
			}
			last = t;
			shown = plane->fb_id;
		}
		drmModeFreePlane(plane);
		usleep(500);
	}
	printf("%.1f frames a second, %d late, longest %.1f ms\n", frames / seconds, late, worst);
	return 0;
}

int main(int argc, char **argv)
{
	int fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
	drmSetClientCap(fd, DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1);
	drmModePlaneRes *planes = drmModeGetPlaneResources(fd);
	if (!planes) return perror("planes"), 1;
	for (uint32_t i = 0; i < planes->count_planes; i++) {
		drmModePlane *plane = drmModeGetPlane(fd, planes->planes[i]);
		drmModeFB2 *fb = plane && plane->fb_id ? drmModeGetFB2(fd, plane->fb_id) : NULL;
		if (!fb) continue;
		if (argc > 1) return count(fd, plane->plane_id, atof(argv[1]));
		fprintf(stderr, "plane %u: %ux%u %.4s modifier %llx pitch %u\n", plane->plane_id, fb->width, fb->height,
		        (char *)&fb->pixel_format, (unsigned long long)fb->modifier, fb->pitches[0]);
		int buffer;
		if (fb->modifier || drmPrimeHandleToFD(fd, fb->handles[0], O_RDONLY, &buffer)) continue;
		size_t size = fb->offsets[0] + (size_t)fb->pitches[0] * fb->height;
		unsigned char *p = mmap(NULL, size, PROT_READ, MAP_SHARED, buffer, 0);
		if (p == MAP_FAILED) return perror("mmap"), 1;
		printf("%u %u %.4s %u\n", fb->width, fb->height, (char *)&fb->pixel_format, fb->pitches[0]);
		fwrite(p + fb->offsets[0], 1, size - fb->offsets[0], stdout);
		return 0;
	}
	return fputs("nothing on the screen that can be read\n", stderr), 1;
}
