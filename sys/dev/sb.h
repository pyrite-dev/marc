#ifndef __SB_H__
#define __SB_H__

#define SB_RESET      0x06
#define SB_READ	      0x0a
#define SB_WRITE      0x0c
#define SB_RSTATUS    0x0e
#define SB_ACK16      0x0f
#define SB_MIXER_ADDR 0x04
#define SB_MIXER_DATA 0x05

#define SB_CMD_TIME_CONST  0x40
#define SB_CMD_OUT_RATE	   0x41 /* DSP 4.x: 16-bit output sample rate */
#define SB_CMD_VERSION	   0xe1
#define SB_CMD_SPEAKER_ON  0xd1
#define SB_CMD_SPEAKER_OFF 0xd3
#define SB_CMD_DMA8_OUT	   0x14
#define SB_CMD_DMA8_OUT16  0xc0 /* DSP 4.x: mode byte follows, bit5 stereo */
#define SB_CMD_DMA16_OUT   0xb0 /* DSP 4.x: mode bit5 stereo, bit4 signed */
#define SB_CMD_DMA8_AUTO   0xc6 /* DSP 4.x: 8-bit auto-init, mode follows */
#define SB_CMD_DMA16_AUTO  0xb6 /* DSP 4.x: 16-bit auto-init, mode follows */
#define SB_CMD_BLOCK_SIZE  0x48 /* DSP 2.x+: auto-init block size - 1 */
#define SB_CMD_DMA8_LOOP   0x1c /* DSP 2.x+: 8-bit auto-init output */
#define SB_CMD_HALT_DMA16  0xd5
#define SB_CMD_HALT_DMA8   0xd0
#define SB_CMD_EXIT_AUTO16 0xd9
#define SB_CMD_EXIT_AUTO8  0xda

#define SB_DMA_BUFSIZE 8192

#endif
