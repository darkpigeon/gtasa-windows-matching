# a file as a C array: cmake -DIN=file -DOUT=header.h -P bin2h.cmake
file(READ ${IN} hex HEX)
string(LENGTH "${hex}" length)
math(EXPR bytes "${length} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," body "${hex}")
string(REGEX REPLACE "(0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,)" "\\1\n" body "${body}")
file(WRITE ${OUT} "// generated from crashprx/ (port/psp/CMakeLists.txt): the crash catcher, ${bytes} bytes\nstatic const unsigned char pspCrashPrx[${bytes}] __attribute__((aligned(64))) = {\n${body}\n};\n")
