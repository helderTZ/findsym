#ifndef FINDSYM_H_
#define FINDSYM_H_

#define _GNU_SOURCE
#include <dlfcn.h>
#include <link.h>
#include <elf.h>
#include <stddef.h>
#include <stdlib.h>

typedef struct {
    const char** items;
    size_t size;
    size_t capacity;
} Symbols;

/**
 * @brief finds all symbols from shared object
 * 
 * @param dll handle to shared obejct given by dlopen()
 * @param symbols pointer to a Symbols struct
 * @return int 0 for OK, 1 for error in case dlinfo() fails (check dlerror())
 */
int findsym(void* dll, Symbols* symbols);

#define SYMBOLS_INITIAL_CAPACITY 256

// adapted from nob.h's nob_da_reserve (https://github.com/tsoding/nob.h/blob/main/nob.h)
#define symbols_reserve(symbols, new_capacity)                  \
    do {                                                        \
        if ((new_capacity) > (symbols)->capacity) {             \
            if ((symbols)->capacity == 0) {                     \
                (symbols)->capacity = SYMBOLS_INITIAL_CAPACITY; \
            }                                                   \
            while ((new_capacity) > (symbols)->capacity) {      \
                (symbols)->capacity *= 2;                       \
            }                                                   \
            (symbols)->items = (const char**)realloc((symbols)->items, (symbols)->capacity * sizeof(*(symbols)->items)); \
        }                                                       \
    } while (0)

// adapted from nob.h's nob_da_append (https://github.com/tsoding/nob.h/blob/main/nob.h)
#define symbols_append(symbols, item)                   \
    do {                                                \
        symbols_reserve((symbols), (symbols)->size+1);  \
        (symbols)->items[(symbols)->size++] = (item);   \
    } while (0)

// adapted from nob.h's nob_da_free (https://github.com/tsoding/nob.h/blob/main/nob.h)
#define symbols_free(symbols)   \
    do {                        \
        free((symbols)->items); \
    } while (0)

#ifdef FINDSYM_IMPLEMENTATION

typedef struct {
    Symbols* symbols;
    void* base;
} SymbolTable;

int find_symbols(struct dl_phdr_info* info, size_t unused, void* data);
size_t count_gnu_hash_symbols(ElfW(Dyn)* dyn);

int findsym(void* dll, Symbols* symbols) {
    SymbolTable symbol_table = {0};
    symbol_table.symbols = symbols;

    struct link_map* lm = NULL;
    if (dlinfo(dll, RTLD_DI_LINKMAP, &lm) != 0) {
        return 1;
    }
    symbol_table.base = (void*)lm->l_addr;

    dl_iterate_phdr(find_symbols, &symbol_table);

    return 0;
}

int find_symbols(struct dl_phdr_info* info, size_t unused, void* data) {
    (void)unused;
    SymbolTable* symtable = (SymbolTable*)(data);

    // Match by the memory load base of the module
    if ((void*)info->dlpi_addr != symtable->base) {
        return 0; // continue iterating, not this module
    }

    const ElfW(Phdr)* phdr = info->dlpi_phdr;
    ElfW(Dyn)* dynamic = NULL;

    // locate PT_DYNAMIC segment
    for (int i = 0; i < info->dlpi_phnum; i++) {
        if (phdr[i].p_type == PT_DYNAMIC) {
            dynamic = (ElfW(Dyn)*)(info->dlpi_addr + phdr[i].p_vaddr);
            break;
        }
    }
    if (!dynamic) return 0;

    ElfW(Sym)* symtab   = NULL;
    const char* strtab  = NULL;
    size_t symbol_count = 0;

    // Parse dynamic entries
    for (ElfW(Dyn)* d = dynamic; d->d_tag != DT_NULL; d++) {
        switch (d->d_tag) {
            case DT_SYMTAB:
                // found symbol table
                symtab = (ElfW(Sym)*)(d->d_un.d_ptr);
                break;

            case DT_STRTAB:
                // found string table
                strtab = (const char*)(d->d_un.d_ptr);
                break;

            case DT_HASH: {
                // found SYSV hash, can get the number of symbols immeadiately
                uint32_t* hashtab = (uint32_t*)(d->d_un.d_ptr);
                symbol_count = hashtab[1];
                break;
            }
        }
    }

    // If SYSV hash is missing, use GNU hash
    if (symbol_count == 0) {
        symbol_count = count_gnu_hash_symbols(dynamic);
    }

    if (!symtab || !strtab || symbol_count == 0) return 0;

    // resize dynamic array if needed
    symbols_reserve(symtable->symbols, symbol_count);
    for (size_t i = 0; i < symbol_count; i++) {
        const char* name = strtab + symtab[i].st_name;
        symbols_append(symtable->symbols, name);
    }

    // found and collected all symbols, stop iterating
    return 1;
}

size_t count_gnu_hash_symbols(ElfW(Dyn)* dyn) {
    ElfW(Word)* gnu_hash = NULL;
    for (ElfW(Dyn)* d = dyn; d->d_tag != DT_NULL; d++) {
        if (d->d_tag == DT_GNU_HASH)
            gnu_hash = (ElfW(Word)*)(d->d_un.d_ptr);
    }
    if (!gnu_hash) return 0;

    uint32_t nbuckets    = gnu_hash[0];
    uint32_t symoffset   = gnu_hash[1];
    uint32_t bloom_words = gnu_hash[2];

    ElfW(Addr)* bloom = (ElfW(Addr)*)(gnu_hash + 4);
    uint32_t* buckets = (uint32_t*)(bloom + bloom_words);
    uint32_t* chains  = buckets + nbuckets;

    size_t max_chain = 0;

    for (uint32_t i = 0; i < nbuckets; i++) {
        uint32_t b = buckets[i];
        if (!b) continue;

        uint32_t idx = b - symoffset;

        while (1) {
            uint32_t h = chains[idx++];
            if ((size_t)idx > max_chain) max_chain = (size_t)idx;
            if (h & 1) break; // end of chain
        }
    }

    return max_chain + symoffset;
}

#endif // FINDSYM_IMPLEMENTATION

#endif // FINDSYM_H_
