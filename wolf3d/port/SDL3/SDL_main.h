// The game's main() is wolf3d_main, called by the platform (port.h); C linkage, as port.h declares it
#pragma once
#ifdef __cplusplus
extern "C"
#endif
int wolf3d_main(int argc, char *argv[]);
#define main wolf3d_main
