#ifndef __SYS_SOUNDCARD_H__
#define __SYS_SOUNDCARD_H__

/* subset of OSS */

#include <sys/ioctl.h>

#define AFMT_QUERY     0x00000000
#define AFMT_MU_LAW    0x00000001
#define AFMT_A_LAW     0x00000002
#define AFMT_IMA_ADPCM 0x00000004
#define AFMT_U8	       0x00000008
#define AFMT_S16_LE    0x00000010
#define AFMT_S16_BE    0x00000020
#define AFMT_S8	       0x00000040
#define AFMT_U16_LE    0x00000080
#define AFMT_U16_BE    0x00000100
#define AFMT_MPEG      0x00000200
#define AFMT_AC3       0x00000400
#define AFMT_S32_LE    0x00001000
#define AFMT_S32_BE    0x00002000
#define AFMT_FLOAT     0x00004000

typedef struct audio_buf_info {
	int fragments;	/* number of available fragments */
	int fragstotal; /* total number of fragments */
	int fragsize;	/* fragment size in bytes */
	int bytes;	/* available bytes */
} audio_buf_info;

typedef struct count_info {
	int bytes;  /* total bytes transferred */
	int blocks; /* number of fragment transitions */
	int ptr;    /* current DMA pointer offset */
} count_info;

#define DSP_CAP_REVISION 0x000000ff
#define DSP_CAP_DUPLEX	 0x00000100
#define DSP_CAP_REALTIME 0x00000200
#define DSP_CAP_BATCH	 0x00000400
#define DSP_CAP_COPROC	 0x00000800
#define DSP_CAP_TRIGGER	 0x00001000
#define DSP_CAP_MMAP	 0x00002000
#define DSP_CAP_MULTI	 0x00004000

#define SNDCTL_DSP_RESET      _IO('P', 0)
#define SNDCTL_DSP_SYNC	      _IO('P', 1)
#define SNDCTL_DSP_SPEED      _IOWR('P', 2, int)
#define SNDCTL_DSP_STEREO     _IOWR('P', 3, int)
#define SNDCTL_DSP_GETBLKSIZE _IOWR('P', 4, int)
#define SNDCTL_DSP_SETFMT     _IOWR('P', 5, int)
#define SNDCTL_DSP_SAMPLESIZE SNDCTL_DSP_SETFMT
#define SNDCTL_DSP_CHANNELS   _IOWR('P', 6, int)
#define SNDCTL_DSP_POST	      _IO('P', 8)
#define SNDCTL_DSP_GETFMTS    _IOR('P', 11, int)
#define SNDCTL_DSP_GETOSPACE  _IOR('P', 12, audio_buf_info)
#define SNDCTL_DSP_GETISPACE  _IOR('P', 13, audio_buf_info)
#define SNDCTL_DSP_NONBLOCK   _IO('P', 14)
#define SNDCTL_DSP_GETCAPS    _IOR('P', 15, int)
#define SNDCTL_DSP_GETTRIGGER _IOR('P', 16, int)
#define SNDCTL_DSP_SETTRIGGER _IOW('P', 16, int)
#define SNDCTL_DSP_GETIPTR    _IOR('P', 17, count_info)
#define SNDCTL_DSP_GETOPTR    _IOR('P', 18, count_info)
#define SNDCTL_DSP_SETDUPLEX  _IO('P', 22)
#define SNDCTL_DSP_GETODELAY  _IOR('P', 23, int)

#define SOUND_MIXER_VOLUME 0
#define SOUND_MIXER_PCM	   4
#define SOUND_MASK_VOLUME  (1 << SOUND_MIXER_VOLUME)
#define SOUND_MASK_PCM	   (1 << SOUND_MIXER_PCM)

#define SOUND_MIXER_READ_VOLUME	    _IOR('M', SOUND_MIXER_VOLUME, int)
#define SOUND_MIXER_WRITE_VOLUME    _IOWR('M', SOUND_MIXER_VOLUME, int)
#define SOUND_MIXER_READ_PCM	    _IOR('M', SOUND_MIXER_PCM, int)
#define SOUND_MIXER_WRITE_PCM	    _IOWR('M', SOUND_MIXER_PCM, int)
#define SOUND_MIXER_READ_DEVMASK    _IOR('M', 100, int)
#define SOUND_MIXER_READ_RECMASK    _IOR('M', 101, int)
#define SOUND_MIXER_READ_STEREODEVS _IOR('M', 102, int)
#define SOUND_MIXER_READ_CAPS	    _IOR('M', 103, int)

#define SOUND_PCM_WRITE_RATE	 SNDCTL_DSP_SPEED
#define SOUND_PCM_WRITE_CHANNELS SNDCTL_DSP_CHANNELS
#define SOUND_PCM_WRITE_BITS	 SNDCTL_DSP_SETFMT
#define SOUND_PCM_POST		 SNDCTL_DSP_POST
#define SOUND_PCM_RESET		 SNDCTL_DSP_RESET
#define SOUND_PCM_SYNC		 SNDCTL_DSP_SYNC

#endif
