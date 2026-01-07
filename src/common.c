#include <silly/common.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __GNUC__
#include <cpuid.h>
#endif
#ifdef __linux__
static i32 get_base_address(uintptr_t* base_address)
{
    if(!base_address) return -5;

    // /proc/self/maps ==  /proc/<current_pid>/maps
    FILE* maps_file = fopen("/proc/self/maps", "r");
    if(!maps_file) return -6;

    uintptr_t addr = 0;
    if(fscanf(maps_file,"%lx-",&addr) != 1) return -7;
    *base_address = addr;

    fclose(maps_file);
    return 0;
}
typedef struct
{
    u8      pad1[40];
    u64     e_shoff;
    u8      pad2[10];
    u16     e_shentsize;
    u16     e_shnum;
    u16     e_shstrndx;
} elf64_header_t;
typedef struct
{
    u32     sh_name;
    u32     sh_type;
    u64     pad1[2];

    u64     sh_offset;
    u64     sh_size;
    u32     sh_link;
    u32     pad2[5];
} section64_header_t;
typedef struct
{
    u32     st_name;
    u8      st_info;
    u8      st_other;
    u8      st_shndx;
    u64     st_value;
    u64     st_size;
} sym64_t;

void free_function_table(ftable_t* table)
{
    if(!table) return;
    while(table->num_entries--) kfree(table->names[table->num_entries]);
    kfree(table->names);
    kfree(table->pointers);
}
i32 get_function_table(const char* filename, const char* section_name,ftable_t* table)
{
    if(!(filename && section_name && table)) return -1;
    FILE *fd = fopen(filename, "rb");
    if(!fd) return -1;

    elf64_header_t ehdr;
    if(fread(&ehdr,sizeof(ehdr),1, fd) != 1)
    {
        fclose(fd);
        return -1;
    }

    section64_header_t* shdr = kmalloc(ehdr.e_shentsize * ehdr.e_shnum);
    fseek(fd, ehdr.e_shoff, SEEK_SET);
    if(fread(shdr, ehdr.e_shentsize, ehdr.e_shnum, fd) != ehdr.e_shnum)
    {
        kfree(shdr);
        fclose(fd);
        return -1;
    }

    section64_header_t sh_strtab = shdr[ehdr.e_shstrndx];
    char* section_names = kmalloc(sh_strtab.sh_size);
    fseek(fd, sh_strtab.sh_offset, SEEK_SET);
    if(fread(section_names,1,sh_strtab.sh_size, fd) != sh_strtab.sh_size)
    {
        kfree(section_names);
        kfree(shdr);
        fclose(fd);
        return -1;
    }

    i32 target_section_index = -1;
    for (i32 i = 0; i < ehdr.e_shnum; i++)
    {
        if (strcmp(section_names + shdr[i].sh_name, section_name) == 0)
        {
            target_section_index = i;
            break;
        }
    }
    if (target_section_index < 0)
    {
        kfree(section_names);
        kfree(shdr);
        fclose(fd);
        return -2;
    }
    section64_header_t* symtab = NULL;
    for (int i = 0; i < ehdr.e_shnum; i++)
    {
        if (shdr[i].sh_type == 0x2) // SHT_SYMTAB
        {
            symtab = &shdr[i];
            break;
        }
    }
    if (!symtab)
    {
        kfree(section_names);
        kfree(shdr);
        fclose(fd);
        return -3;
    }

    section64_header_t* strtab = &shdr[symtab->sh_link];
    char* strs = kmalloc(strtab->sh_size);
    fseek(fd, strtab->sh_offset, SEEK_SET);
    if(fread(strs, 1, strtab->sh_size, fd) != strtab->sh_size)
    {
        kfree(strs);
        kfree(section_names);
        kfree(shdr);
        fclose(fd);
        return -1;
    }
    u64 symcount = symtab->sh_size / sizeof(sym64_t);
    sym64_t* symbols = kmalloc(symtab->sh_size);
    fseek(fd, symtab->sh_offset, SEEK_SET);
    if(fread(symbols,sizeof(sym64_t),symcount, fd) != symcount)
    {
        kfree(symbols);
        kfree(strs);
        kfree(section_names);
        kfree(shdr);
        fclose(fd);
        return -1;
    }

    table->num_entries = 0;
    for(u64 i = 0;i < symcount;i++)
    {
        sym64_t* s = &symbols[i];
        if ((s->st_info & 0xf) == 0x2 && s->st_shndx == target_section_index) table->num_entries++;
    }
    if(table->num_entries == 0)
    {
        kfree(symbols);
        kfree(strs);
        kfree(section_names);
        kfree(shdr);
        fclose(fd);
        return -4;
    }
    table->names = kmalloc(sizeof(char*) * table->num_entries);
    table->pointers = kmalloc(sizeof(void*) * table->num_entries);

    u32 err,index = 0;
    uintptr_t base_addr;
    err = get_base_address(&base_addr);
    if(err != 0)
    {
        kfree(symbols);
        kfree(strs);
        kfree(section_names);
        kfree(shdr);
        fclose(fd);
        return err;
    }
    for (u64 i = 0; i < symcount; i++)
    {
        sym64_t* s = &symbols[i];
        // skip if symbol is not a function or not inside required section
        if ((s->st_info & 0xf) != 0x2 || s->st_shndx != target_section_index) continue;

        table->pointers[index] = (void*)(base_addr + s->st_value);
        table->names[index] = kstrdup(strs + s->st_name);
        index++;
    }

    kfree(symbols);
    kfree(strs);
    kfree(section_names);
    kfree(shdr);
    fclose(fd);
    return 0;
}
#endif // __linux__

// Error logging

void log_error([[maybe_unused]]error_severity_e severity,const char* message)
{
    printf("%s\n",message);
}

// Memory

#ifdef SILLY_DEBUG
static u64 total_allocated_mem = 0;

char* kstrdup(const char *src)
{
    if(!src) return NULL;
    u64 size = strlen(src);
    char* ptr = kmalloc(size + 1);
    memcpy(ptr,src,size + 1);
    return ptr;
}
void* kmalloc(u64 size)
{
    if(size == 0) return NULL;
    u64* mem = malloc(size + 8);
    total_allocated_mem += size;
    mem[0] = size;
#ifdef SILLY_MEMORY_LOG
    char inf_msg[30];
    sprintf(inf_msg,"ALLOC:%lu\n",size);
    LOG_INFO(inf_msg);
#endif
    return mem + 1;
}
void* krealloc(void* ptr,u64 new_size)
{
    if(!ptr) return kmalloc(new_size);

    u64* new_allocation = ((u64*)ptr - 1);
    total_allocated_mem -= *new_allocation;
    new_allocation = realloc(new_allocation,new_size + 8);
    total_allocated_mem += new_size;
    new_allocation[0] = new_size;

    return new_allocation + 1;
}
void kfree(void* ptr)
{
    if(!ptr) return;
    u64* allocation = (u64*)ptr - 1;
    total_allocated_mem -= *allocation;

#ifdef SILLY_MEMORY_LOG
    char inf_msg[15];
    sprintf(inf_msg,"FREE:%lu\n",*allocation);
    LOG_INFO(inf_msg);
#endif

    free(allocation);
}
u64 get_num_allocated_bytes()
{
    return total_allocated_mem;
}

#else
inline void kfree(void* ptr)
{
    free(ptr);
}
inline void* kmalloc(u64 size)
{
    return malloc(size);
}
inline u64 get_num_allocated_bytes()
{
    return 0;
}
inline void* krealloc(void* ptr,u64 new_size)
{
    return krealloc(ptr,new_size);
}
inline char* kstrdup(const char *src)
{
    return strdup(src);
}
#endif
//FNV-1a
u32 hash_32(const char* str)
{
    u32 h = 2166136261UL;
    while(*str)
    {
        h ^= *(str++);
        h *= 16777619;
    }
    return h;
}
float rand_float(float min,float max)
{
    float scale = rand() / (float) RAND_MAX;
    return min + scale * (max - min);
}
void cpuid(u32* eax,u32* ebx,u32* ecx,u32* edx)
{
#ifdef __GNUC__
    u32 level = *eax;
    __get_cpuid(level, eax, ebx, ecx, edx);
#else
    static_assert(0,"No cpuid implementation provided");
#endif
}
void sleep(u32 ms)
{
    SDL_Delay(ms);
}
