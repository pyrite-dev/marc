#ifndef __SYS_AUDIODEV_H__
#define __SYS_AUDIODEV_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/audio.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern struct cdevsw audio_cdevsw;

dev_t audiodev_init(struct device* device, const struct audio_ops* ops);
void  audiodev_detach(struct audio* audio);
#endif

__END_EXTERN_C__

#endif
