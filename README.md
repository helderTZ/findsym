# findsym

_findsym_ is an stb style header only C library that gives all symbol names from a given shared object in a dynamic array of strings.

>  **NOTE:** if you would like a more object oriented approach in C++ check SymbolFinder.

Example:
```c++
#define FINDSYM_IMPLEMENTATION
#include "findsym.h"
#include <stdio.h>

int main(int argc, char* argv[]) {
    void* dll = dlopen(argv[1], RTLD_NOW);
    if (!dll) {
        printf("%s\n", dlerror());
        return 1;
    }

    Symbols symbols = {0};
    if(findsym(dll, &symbols) != 0) {
        printf("%s\n", dlerror());
        return 1;
    }

    for(size_t i = 0; i < symbols.size; i++) {
        printf("%s ", symbols.items[i]);
    }
    printf("\nFound %lu symbols.\n", symbols.size);

    dlclose(dll);
    symbols_free(&symbols);

    return 0,
}
```
