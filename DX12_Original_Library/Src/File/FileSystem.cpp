#include "FileSystem.h"

bool FileSystem::Setup()
{
	isInitialized = true;
	return true;
}

void FileSystem::Shutdown()
{
	isInitialized = false;
}
