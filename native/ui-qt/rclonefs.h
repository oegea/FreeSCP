//---------------------------------------------------------------------------
// rclonefs.h - cloud storage through rclone as one more protocol of the engine (docs/adr/0016).
//---------------------------------------------------------------------------
#ifndef RCLONEFS_H
#define RCLONEFS_H

#include <string>

void registerRcloneFileSystem(std::string (*text)(const char * english));

#endif
