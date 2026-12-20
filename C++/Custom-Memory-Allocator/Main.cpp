#include <cctype>

static unsigned char Heap[1024 * 1024];
static unsigned char* heap_ptr = Heap;

void* alloc(size_t size)
{
    void* p = heap_ptr;
    heap_ptr += size;
    return p;

}