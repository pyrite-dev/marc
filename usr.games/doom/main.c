//doomgeneric for marc
/* TODO: implement an actual input device type instead of using stdin for keyboard input */

#include <doomkeys.h>
#include <m_argv.h>
#include <doomgeneric.h>

#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/fb.h>
#include <sys/time.h>
#include <sys/ioctl.h>

#include <termios.h>

static int FrameBufferFd = -1;
static unsigned char *FrameBuffer = 0;
static size_t FrameBufferSize = 0;
static int FbBytes = 0;

static int KeyboardFd = -1;

#define KEYQUEUE_SIZE 64

static unsigned short s_KeyQueue[KEYQUEUE_SIZE];
static unsigned int s_KeyQueueWriteIndex = 0;
static unsigned int s_KeyQueueReadIndex = 0;

static unsigned int s_PositionX = 0;
static unsigned int s_PositionY = 0;

static struct fb_info s_FramebufferInfo;

uint32_t DG_GetTicksMs();

static int addKeyToQueue(int pressed, unsigned char key)
{
    unsigned int next = (s_KeyQueueWriteIndex + 1) % KEYQUEUE_SIZE;

    if (next == s_KeyQueueReadIndex)
        return 0;

    s_KeyQueue[s_KeyQueueWriteIndex] = (unsigned short)((pressed << 8) | key);
    s_KeyQueueWriteIndex = next;
    return 1;
}

#define KEY_HOLD_MS 200
#define KEY_HELD_MAX 16

static struct held_key {
    unsigned char key;
    uint32_t deadline;
} s_HeldKeys[KEY_HELD_MAX];

static void releaseExpiredKeys(void)
{
    uint32_t now = DG_GetTicksMs();
    int i;

    for (i = 0; i < KEY_HELD_MAX; i++)
    {
        if (s_HeldKeys[i].key != 0 && (int32_t)(now - s_HeldKeys[i].deadline) >= 0)
        {
            if (addKeyToQueue(0, s_HeldKeys[i].key))
                s_HeldKeys[i].key = 0;
        }
    }
}

static void addKeyPress(unsigned char key)
{
    uint32_t now = DG_GetTicksMs();
    int freeSlot = -1;
    int i;

    if (key == 0)
        return;

    for (i = 0; i < KEY_HELD_MAX; i++)
    {
        if (s_HeldKeys[i].key == key)
        {
            s_HeldKeys[i].deadline = now + KEY_HOLD_MS;
            return;
        }

        if (s_HeldKeys[i].key == 0 && freeSlot < 0)
            freeSlot = i;
    }

    if (freeSlot < 0)
        return;

    if (!addKeyToQueue(1, key))
        return;

    s_HeldKeys[freeSlot].key = key;
    s_HeldKeys[freeSlot].deadline = now + KEY_HOLD_MS;
}

static void handlePlainKey(unsigned char c)
{
    if (c == '\r' || c == '\n')
        addKeyPress(KEY_ENTER);
    else if (c == '\t')
        addKeyPress(KEY_TAB);
    else if (c == 0x7f || c == 0x08)
        addKeyPress(KEY_BACKSPACE);
    else if (c == ' ')
        addKeyPress(KEY_USE);
    else if (c >= 1 && c <= 26)
        addKeyPress(KEY_FIRE); /* Ctrl+letter */
    else if (c >= 'A' && c <= 'Z')
        addKeyPress((unsigned char)(c - 'A' + 'a'));
    else if (c >= 32 && c < 127)
        addKeyPress(c);
}


struct termios orig_termios;
static int HaveOrigTermios = 0;

void disableRawMode()
{
  //printf("returning original termios\n");
  if (HaveOrigTermios)
    tcsetattr(KeyboardFd, TCSAFLUSH, &orig_termios);
}

void enableRawMode()
{
  struct termios raw;

  if (KeyboardFd < 0)
    return;

  if (tcgetattr(KeyboardFd, &orig_termios) < 0)
    return;

  HaveOrigTermios = 1;
  atexit(disableRawMode);

  raw = orig_termios;
  raw.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
  raw.c_iflag &= ~(IXON | ICRNL | INLCR | BRKINT);
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 0;
  tcsetattr(KeyboardFd, TCSAFLUSH, &raw);
}

static uint32_t packPixel(uint32_t src)
{
    uint8_t r = (src >> 16) & 0xff;
    uint8_t g = (src >> 8) & 0xff;
    uint8_t b = src & 0xff;

    if (s_FramebufferInfo.bpp == 16)
    {
        uint32_t p = 0;
        p |= ((uint32_t)r * ((1u << s_FramebufferInfo.red_mask_size) - 1) / 255) << s_FramebufferInfo.red_mask_pos;
        p |= ((uint32_t)g * ((1u << s_FramebufferInfo.green_mask_size) - 1) / 255) << s_FramebufferInfo.green_mask_pos;
        p |= ((uint32_t)b * ((1u << s_FramebufferInfo.blue_mask_size) - 1) / 255) << s_FramebufferInfo.blue_mask_pos;
        return p;
    }

    if (s_FramebufferInfo.bpp == 24 || s_FramebufferInfo.bpp == 32)
    {
        uint32_t p = 0;
        p |= ((uint32_t)r * ((1u << s_FramebufferInfo.red_mask_size) - 1) / 255) << s_FramebufferInfo.red_mask_pos;
        p |= ((uint32_t)g * ((1u << s_FramebufferInfo.green_mask_size) - 1) / 255) << s_FramebufferInfo.green_mask_pos;
        p |= ((uint32_t)b * ((1u << s_FramebufferInfo.blue_mask_size) - 1) / 255) << s_FramebufferInfo.blue_mask_pos;
        return p;
    }

    return src;
}

void DG_Init()
{
    FrameBufferFd = open("/dev/fb0", O_RDWR);

    if (FrameBufferFd >= 0)
    {
        printf("Getting framebuffer info...\n");
        if (ioctl(FrameBufferFd, FBIOGETINFO, &s_FramebufferInfo) < 0)
        {
            printf("Unable to obtain framebuffer info!\n");
            exit(1);
        }

        if (s_FramebufferInfo.bpp == 15 || s_FramebufferInfo.bpp == 16)
            FbBytes = 2;
        else if (s_FramebufferInfo.bpp == 24 || s_FramebufferInfo.bpp == 32)
            FbBytes = 4;

        if (FbBytes == 0)
        {
            printf("Unsupported framebuffer bpp: %d\n", s_FramebufferInfo.bpp);
            exit(1);
        }

        FrameBufferSize = (size_t)s_FramebufferInfo.pitch * (size_t)s_FramebufferInfo.height;
        FrameBuffer = malloc(FrameBufferSize);
        if (FrameBuffer == NULL)
        {
            printf("Out of memory for framebuffer\n");
            exit(1);
        }
    }
    else
    {
        printf("Opening FrameBuffer device failed!\n");
    }

    KeyboardFd = open("/dev/tty", O_RDONLY);

    if (KeyboardFd < 0)
        KeyboardFd = open("/dev/console", O_RDONLY);

    if (KeyboardFd < 0)
        KeyboardFd = open("/dev/tty0", O_RDONLY);

    if (KeyboardFd < 0)
        KeyboardFd = STDIN_FILENO;

    enableRawMode();

    if (KeyboardFd >= 0)
    {
        //enter non-blocking mode
        int on = 1;
        ioctl(KeyboardFd, FIONBIO, &on);
    }

    int argPosX = 0;
    int argPosY = 0;

    argPosX = M_CheckParmWithArgs("-posx", 1);
    if (argPosX > 0)
    {
        sscanf(myargv[argPosX + 1], "%d", &s_PositionX);
    }

    argPosY = M_CheckParmWithArgs("-posy", 1);
    if (argPosY > 0)
    {
        sscanf(myargv[argPosY + 1], "%d", &s_PositionY);
    }
}

static unsigned char s_InBuf[64];
static int s_InLen = 0;
static int s_InAge = 0;

static int parseKey(const unsigned char* buf, int len, int flush)
{
    int i;

    if (buf[0] != 0x1b)
    {
        handlePlainKey(buf[0]);
        return 1;
    }

    /* A lone Escape (no sequence follows). */
    if (len < 2)
    {
        if (!flush)
            return 0;
        addKeyPress(KEY_ESCAPE);
        return 1;
    }

    if (buf[1] == '[')
    {
        int num = -1;

        for (i = 2; i < len && buf[i] >= '0' && buf[i] <= '9'; i++)
        {
            if (num < 0)
                num = 0;
            num = num * 10 + (buf[i] - '0');
        }

        if (i >= len)
        {
            if (!flush)
                return 0;
            addKeyPress(KEY_ESCAPE);
            return 1;
        }

        if (buf[i] == '~')
        {
            switch (num)
            {
            case 1: addKeyPress(KEY_HOME); break;
            case 2: addKeyPress(KEY_INS); break;
            case 3: addKeyPress(KEY_DEL); break;
            case 5: addKeyPress(KEY_PGUP); break;
            case 6: addKeyPress(KEY_PGDN); break;
            case 11: addKeyPress(KEY_F1); break;
            case 12: addKeyPress(KEY_F2); break;
            case 13: addKeyPress(KEY_F3); break;
            case 14: addKeyPress(KEY_F4); break;
            case 15: addKeyPress(KEY_F5); break;
            case 17: addKeyPress(KEY_F6); break;
            case 18: addKeyPress(KEY_F7); break;
            case 19: addKeyPress(KEY_F8); break;
            case 20: addKeyPress(KEY_F9); break;
            case 21: addKeyPress(KEY_F10); break;
            case 23: addKeyPress(KEY_F11); break;
            case 24: addKeyPress(KEY_F12); break;
            }
        }
        else
        {
            switch (buf[i])
            {
            case 'A': addKeyPress(KEY_UPARROW); break;
            case 'B': addKeyPress(KEY_DOWNARROW); break;
            case 'C': addKeyPress(KEY_RIGHTARROW); break;
            case 'D': addKeyPress(KEY_LEFTARROW); break;
            case 'H': addKeyPress(KEY_HOME); break;
            case 'F': addKeyPress(KEY_END); break;
            case 'Z': addKeyPress(KEY_TAB); break; /* shift-tab */
            }
        }

        return i + 1;
    }

    if (buf[1] == 'O')
    {
        if (len < 3)
        {
            if (!flush)
                return 0;
            addKeyPress(KEY_ESCAPE);
            return 1;
        }

        switch (buf[2])
        {
        case 'P': addKeyPress(KEY_F1); break;
        case 'Q': addKeyPress(KEY_F2); break;
        case 'R': addKeyPress(KEY_F3); break;
        case 'S': addKeyPress(KEY_F4); break;
        }

        return 3;
    }

    /* Alt+key: drop the Alt prefix and let the key itself through. */
    return 1;
}

static void handleKeyInput()
{
    unsigned char tmp[64];
    int n;
    int got = 0;
    int i = 0;
    int used;

    if (KeyboardFd < 0)
    {
        return;
    }

    while ((n = read(KeyboardFd, tmp, sizeof(tmp))) > 0)
    {
        if (s_InLen + n > (int)sizeof(s_InBuf))
            n = (int)sizeof(s_InBuf) - s_InLen;
        if (n <= 0)
            break;

        memcpy(s_InBuf + s_InLen, tmp, n);
        s_InLen += n;
        got = 1;
    }

    if (got)
        s_InAge = 0;
    else
        s_InAge++;

    while (i < s_InLen)
    {
        used = parseKey(s_InBuf + i, s_InLen - i, s_InAge >= 2);
        if (used == 0)
            break;
        i += used;
    }

    if (i > 0)
    {
        memmove(s_InBuf, s_InBuf + i, s_InLen - i);
        s_InLen -= i;
    }

    releaseExpiredKeys();
}

void DG_DrawFrame()
{
    if (FrameBuffer && FrameBufferFd >= 0)
    {
        for (int i = 0; i < DOOMGENERIC_RESY; ++i)
        {
            int y = (int)s_PositionY + i;
            if (y < 0 || y >= s_FramebufferInfo.height)
                continue;

            for (int x = 0; x < DOOMGENERIC_RESX; ++x)
            {
                int dstX = (int)s_PositionX + x;
                uint32_t src;
                uint32_t p;
                size_t off;

                if (dstX < 0 || dstX >= s_FramebufferInfo.width)
                    continue;

                src = DG_ScreenBuffer[i * DOOMGENERIC_RESX + x];
                p = packPixel(src);
                off = (size_t)y * (size_t)s_FramebufferInfo.pitch + (size_t)dstX * (size_t)FbBytes;

                if (FbBytes == 2)
                {
                    uint16_t p16 = (uint16_t)p;
                    memcpy(FrameBuffer + off, &p16, sizeof(p16));
                }
                else
                {
                    memcpy(FrameBuffer + off, &p, FbBytes);
                }
            }
        }

        lseek(FrameBufferFd, 0, SEEK_SET);
        write(FrameBufferFd, FrameBuffer, FrameBufferSize);
    }

    handleKeyInput();
}

void DG_SleepMs(uint32_t ms)
{
    usleep(ms * 1000);
}

uint32_t DG_GetTicksMs()
{
    struct timeval  tp;

    gettimeofday(&tp, NULL);

    return (tp.tv_sec * 1000) + (tp.tv_usec / 1000); /* return milliseconds */
}

int DG_GetKey(int* pressed, unsigned char* doomKey)
{
    if (s_KeyQueueReadIndex == s_KeyQueueWriteIndex)
    {
        //key queue is empty

        return 0;
    }
    else
    {
        unsigned short keyData = s_KeyQueue[s_KeyQueueReadIndex];
        s_KeyQueueReadIndex++;
        s_KeyQueueReadIndex %= KEYQUEUE_SIZE;

        *pressed = keyData >> 8;
        *doomKey = keyData & 0xFF;

        return 1;
    }
}

void DG_SetWindowTitle(const char * title)
{
}

int main(int argc, char **argv)
{
    doomgeneric_Create(argc, argv);

    while (1)
    {
        doomgeneric_Tick();
    }


    return 0;
}
