#pragma once
/* 32-bit little-endian ELF structures shared by the loader and the XIP cache */
#include <stdint.h>

#define EI_NIDENT 16
typedef struct {
    uint8_t e_ident[EI_NIDENT];
    uint16_t e_type, e_machine;
    uint32_t e_version, e_entry, e_phoff, e_shoff, e_flags;
    uint16_t e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
} Elf32_Ehdr_t;
typedef struct {
    uint32_t p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align;
} Elf32_Phdr_t;
typedef struct {
    uint32_t sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_addralign, sh_entsize;
} Elf32_Shdr_t;
typedef struct { uint32_t r_offset, r_info; int32_t r_addend; } Elf32_Rela_t;

#define PT_LOAD 1
#define PF_X 1
#define SHT_RELA 4
#define EM_XTENSA 94
#define R_XTENSA_32 1

