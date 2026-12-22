#!/bin/sh
/usr/X11/bin/xlogo -geometry 200x200+50+50 &
/usr/X11/bin/xterm -geometry 80x25+300+50 &
exec /usr/X11/bin/twm
