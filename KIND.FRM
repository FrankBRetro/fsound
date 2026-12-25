; SpIDE form
form kind "Kind of sound" dialog 304 200 modal
label l1 16 16 96 16 "Frames/s:"
combo rate 120 16 168 16 "6258\n8000\n8195\n11025\n12292\n12517\n16390\n22050\n24585\n25033\n32780\n44100\n49170\n50066" max=6
label l2 16 44 96 16 "Values:"
radio r8 120 44 72 16 "8 bits"
radio r16 200 44 80 16 "16 bits"
box b1 8 68 288 24 ""
label l3 16 72 96 16 "Channels:"
radio mono 120 72 72 16 "Mono"
radio stereo 200 72 80 16 "Stereo"
check only 16 104 280 16 "Only play it at this speed"
label l4 40 124 256 16 "(higher or lower, not converted)"
button ok 48 164 96 16 "OK" default close
button cancel 160 164 96 16 "Cancel" cancel
