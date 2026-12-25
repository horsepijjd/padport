cd \TEST
echo PADREAD SNES > OUT.TXT
PADREAD /n 4 /d 300 snes,lpt1,10,delay=3000,sync snes,lpt1,12,delay=3000,sync snes,lpt1,13,delay=3000,sync >> OUT.TXT
echo DONE >> OUT.TXT
