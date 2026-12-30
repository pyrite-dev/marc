#ifndef __SYS_AUDIO_H__
#define __SYS_AUDIO_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/device.h>
#include <sys/mutex.h>
#include <sys/select.h>
#include <sys/spinlock.h>
#include <sys/waiter.h>

#define AUDIO_FORMAT_U8	   1
#define AUDIO_FORMAT_S16LE 2
#define AUDIO_FORMAT_S16BE 4

#define AUDIO_CAP_DUPLEX  1
#define AUDIO_CAP_TRIGGER 2
#define AUDIO_CAP_MMAP	  4
#define AUDIO_CAP_MULTI	  8

struct audio;

struct audio_params {
	unsigned int rate;
	unsigned int format;
	unsigned int channels;
};

struct audio_ops {
	int (*open)(struct audio* audio);
	int (*close)(struct audio* audio);
	int (*start)(struct audio* audio, unsigned char* data, unsigned int len, const struct audio_params* params);
	int (*halt)(struct audio* audio);
	int (*set_params)(struct audio* audio, struct audio_params* params);
	unsigned int formats; /* AUDIO_FORMAT_* bits */
	unsigned int caps;    /* AUDIO_CAP_* bits */
};

#define AUDIO_RING_SIZE	 32768
#define AUDIO_CHUNK_SIZE 8192
#define AUDIO_MAX_VCHAN	 4
#define AUDIO_MIX_RATE	 44100
#define AUDIO_MIN_RATE	 1000
#define AUDIO_MAX_RATE	 192000

struct audio_vchan {
	int		    used;
	pid_t		    pid;
	int		    refs;
	int		    busy; /* operations holding the vchan */
	struct audio_params params;
	unsigned char	    ring[AUDIO_RING_SIZE];
	unsigned int	    head;
	unsigned int	    tail;
	unsigned int	    count;
	unsigned int	    reserved; /* space claimed by writers copying in */
	unsigned int	    played;
	unsigned int	    phase; /* resample position, 16.16 input frames */
	int		    error;
};

struct audio {
	struct device* device;
	dev_t	       dev;
	dev_t	       mixer_dev;

	const struct audio_ops* ops;
	unsigned int		formats; /* ops formats minus unsupported */

	spinlock_t     lock;
	spinlock_t     start_lock;
	spinlock_t     pump_lock;
	waiter_t       wait;
	struct selinfo sel_write;

	int inflight; /* chunks queued to the provider, 0..2 */
	int volume_l;
	int volume_r;

	unsigned char	   chunk[2][AUDIO_CHUNK_SIZE];
	unsigned int	   chunk_next;
	unsigned int	   generation; /* bumped by detach */
	unsigned int	   chunk_gen[2];
	unsigned int	   chunk_mask[2];
	struct audio_vchan vchans[AUDIO_MAX_VCHAN];
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void audio_done(struct audio* audio);
#endif

__END_EXTERN_C__

#endif
