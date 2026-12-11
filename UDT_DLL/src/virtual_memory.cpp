#include "virtual_memory.hpp"
#include "macros.hpp"


#if defined(_WIN32)


#include <windows.h>


void* VirtualMemoryReserve(uptr byteCount)
{
	return VirtualAlloc(NULL, (SIZE_T)byteCount, MEM_RESERVE, PAGE_READWRITE);
}

bool VirtualMemoryCommit(void* address, uptr byteCount)
{
	return VirtualAlloc((LPVOID)address, (SIZE_T)byteCount, MEM_COMMIT, PAGE_READWRITE) != NULL;
}

bool VirtualMemoryDecommit(void* address, uptr byteCount)
{
	return VirtualFree((LPVOID)address, (SIZE_T)byteCount, MEM_DECOMMIT) != FALSE;
}

bool VirtualMemoryDecommitAndRelease(void* address, uptr /*byteCount*/)
{
	return VirtualFree((LPVOID)address, 0, MEM_RELEASE) != FALSE;
}


#else


#include <sys/mman.h>


void* VirtualMemoryReserve(uptr byteCount)
{
	// This must not use a file descriptor per reservation: the usual limit is 1024 per process.
	// "some implementations require fd to be -1 if MAP_ANONYMOUS is specified, and portable applications should ensure this."
	void* const address = mmap(NULL, (size_t)byteCount, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if(address == MAP_FAILED)
	{
		return NULL;
	}

	return address;
}

bool VirtualMemoryCommit(void* address, uptr byteCount)
{
	return mprotect(address, (size_t)byteCount, PROT_READ | PROT_WRITE) == 0;
}

bool VirtualMemoryDecommit(void* address, uptr byteCount)
{
	return mprotect(address, (size_t)byteCount, PROT_NONE) == 0;
}

bool VirtualMemoryDecommitAndRelease(void* address, uptr byteCount)
{
	return munmap(address, (size_t)byteCount) == 0;
}


#endif
