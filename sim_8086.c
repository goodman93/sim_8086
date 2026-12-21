
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef uint8_t U8;
typedef uint16_t U16;
typedef uint32_t U32;
typedef int16_t I16;

typedef enum {
    JZ, JL, JLE, JB, JBE, JP, JO, JS, JNZ, JNL, JG, JNB, JA, JNP, JNO, JNS,
    LOOP, LOOPZ, LOOPNZ, JCXZ,
    MOV, ADD, SUB, CMP,
    IN, OUT,
} Mnemonic;

typedef enum {
    TO_CPU, FROM_CPU, IMMEDIATE_RM
} Direction;

typedef enum {
    BYTE, WORD, SIGN_EXTEND, NO_SIGN_EXTEND
} Width;

typedef enum {
    AX, BX, CX, DX, SP, BP, SI, DI, ES, CS, SS, DS, IP, FLAGS,
    AL, BL, CL, DL, AH, BH, CH, DH, 
    BX_SI, BX_DI, BP_SI, BP_DI, EA_SI, EA_DI, EA_BX,
    BX_SI_D8, BX_DI_D8, BP_SI_D8, BP_DI_D8, SI_D8, DI_D8, BP_D8, BX_D8,
    BX_SI_D16, BX_DI_D16, BP_SI_D16, BP_DI_D16, SI_D16, DI_D16, BP_D16, BX_D16,
    DIRECT_ADDRESS, IMMEDIATE,
} Location;

typedef enum {
    DST_LOCATION, SRC_LOCATION,
} LocationPtr;

typedef enum {
    DECODE_REG, DECODE_SR, DECODE_OP_IMMED, DECODE_NONE
} DecodeFlag;

typedef enum {
    CF, PF, AF, ZF, SF, TF, IF, DF, OF
} Flag;

/* Decode Tables */

Location regTable[][8] = {
    { AL, CL, DL, BL, AH, CH, DH, BH },
    { AX, CX, DX, BX, SP, BP, SI, DI }
};

Location srTable[] = {
    ES, CS, SS, DS
};

Location effectiveAddressTable[][8] = {
    { BX_SI, BX_DI, BP_SI, BP_DI, EA_SI, EA_DI, DIRECT_ADDRESS, EA_BX },
    { BX_SI_D8, BX_DI_D8, BP_SI_D8, BP_DI_D8, SI_D8, DI_D8, BP_D8, BX_D8 },
    { BX_SI_D16, BX_DI_D16, BP_SI_D16, BP_DI_D16, SI_D16, DI_D16, BP_D16, BX_D16 },
};

/* CPU State */

U16 cpu[FLAGS + 1];
U16 cpuSnapshot[FLAGS + 1];
U8 memory[1024 * 1024];
U16 binarySize;

U8 *fetch(U16 idx, Location sr)
{
    return NULL;
}

/* Decoder State */

U8 *instruction;
U8 instructionIdx;

Mnemonic mnemonic;
Width width;
Location dst, src;
U16 dstValue, srcValue;

/* Printing */

#define STRING_BUFFER_SIZE 64
char printString[STRING_BUFFER_SIZE];
U16 printIdx;

char *mnemonicStrings[] = {
    "jz", "jl", "jle", "jb", "jbe", "jp", "jo", "js", "jnz", "jnl", "jg", "jnb", "ja", "jnp", "jno", "jns",
    "loop", "loopz", "loopnz", "jcxz",
    "mov", "add", "sub", "cmp",
    "in", "out"
};

char *locationStrings[] = {
    "ax", "bx", "cx", "dx", "sp", "bp", "si", "di", "es", "cs", "ss", "ds", "ip", "flags",
    "al", "bl", "cl", "dl", "ah", "bh", "ch", "dh",
    "bx + si", "bx + di", "bp + si", "bp + di", "si", "di", "bx",
    "bx + si", "bx + di", "bp + si", "bp + di", "si", "di", "bp", "bx",
    "bx + si", "bx + di", "bp + si", "bp + di", "si", "di", "bp", "bx",
};

char *flagStrings[] = {
    "C", "P", "A", "Z", "S", "T", "I", "D", "O"
};

void print_flags(U16 flags)
{
    for (U16 i = 0; i <= OF; i++)
    {
        if (((U16)1 << i) & flags)
        {
            printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "%s", flagStrings[i]);
        }
    }
}

void print_flags_transition(U16 before, U16 after)
{
    if (before != after)
    {
        printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, " flags: ");

        for (U16 i = 0; i <= OF; i++)
        {
            if (((U16)1 << i) & before)
            {
                printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "%s", flagStrings[i]);
            }
        }

        printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "->");

        for (U16 i = 0; i <= OF; i++)
        {
            if (((U16)1 << i) & after)
            {
                printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "%s", flagStrings[i]);
            }
        }
    }
}

void print_flags1(void)
{
    printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, " flags: ");

    for (U16 i = 0; i < OF; i++)
    {
        if (((U16)1 << i) & cpu[FLAGS])
        {
            printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "%s", flagStrings[i]);
        }
    }
}

void print_flags2(void)
{
    printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "->");

    for (U16 i = 0; i < OF; i++)
    {
        if (((U16)1 << i) & cpu[FLAGS])
        {
            printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "%s", flagStrings[i]);
        }
    }
}

U16 print_location(Location location, U16 value, U16 idx)
{
    char *locationString = locationStrings[location];
    char *writeString = printString + printIdx;
    U16 bufferSize = STRING_BUFFER_SIZE - printIdx;

    if (location < BX_SI)
    {
        snprintf(writeString, bufferSize, "%s", locationString);
        return printIdx + strlen(writeString);
    }
    else if (location < BX_SI_D8)
    {
        snprintf(writeString, bufferSize, "[%s]", locationString);
        return printIdx + strlen(writeString);
    }
    else if (location < DIRECT_ADDRESS)
    {
        snprintf(writeString, bufferSize, "[%s + %u]", locationString, value);
        return printIdx + strlen(writeString);
    }
    else if (location == DIRECT_ADDRESS)
    {
        snprintf(writeString, bufferSize, "[%u]", value);
        return printIdx + strlen(writeString);
    }
    else if (location == IMMEDIATE)
    {
        snprintf(writeString, bufferSize, "%u", value);
        return printIdx + strlen(writeString);
    }
    else
    {
        /* Error handling */
        fprintf(stderr, "Encountered invalid location: %u\n", location);
        exit(1);
    }

    return printIdx + strlen(writeString);
}

void print_cpu_transition(void)
{
    U16 diffsFound = 0;

    for (U16 i = 0; i < FLAGS + 1; i++)
    {
        if (cpu[i] != cpuSnapshot[i])
        {
            if (diffsFound == 0)
            {
                printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, " ; ");
                diffsFound++;
            }
            else
            {
                printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, " ");
            }

            printIdx = print_location(i, 0, printIdx);
            printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, ":");

            if (i == FLAGS)
            {
                print_flags(cpuSnapshot[FLAGS]);
                printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "->");
                print_flags(cpu[FLAGS]);
            }
            else
            {
                printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "0x%x->0x%x", 
                                     cpuSnapshot[i], cpu[i]);
            }
        }
    }
}

void print_instruction(void)
{
    printIdx = 0;
    char *writeString = printString;

    /* Mnemonic */
    printIdx += snprintf(printString, STRING_BUFFER_SIZE, "%s ", mnemonicStrings[mnemonic]);
    writeString = printString + printIdx;
        
    if (mnemonic < LOOP)
    {
        /* Jump instruction */
        printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "short %u", dstValue);
        //printf("%s", printString);
        return;
    }
    else if (mnemonic < MOV)
    {
        /* Loop instruction */
        printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "%u", dstValue);
        //printf("%s", printString);
        return;
    }

    /* Destination */
    printIdx = print_location(dst, dstValue, printIdx);

    /* Separating comma */
    snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, ", ");
    printIdx += 2;
    writeString = printString + printIdx;

    /* 'byte' or 'word' string */
    if (src == IMMEDIATE && dst > DH)
    {
        char *widthString = width == BYTE ? "byte" : "word";
        printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "%s ", widthString);
    }

    /* Source */
    printIdx = print_location(src, srcValue, printIdx);
}

void print_reg_transition1(Location location, U8 *ptr)
{
    if (location > DL && location <= DH)
    {
        location -= AH;
        ptr -= 1;
    }
    else if (location > FLAGS && location < AH)
    {
        location -= AL;
    }
    U16 value = *(U16 *)ptr;
    printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, " ; ");
    printIdx = print_location(location, 0, printIdx);
    printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, ": 0x%x->", value);
}

void print_reg_transition2(Location location, U8 *ptr)
{
    if (location > DL && location <= DH)
    {
        ptr -= 1;
    }
    U16 value = *(U16 *)ptr;
    printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, "0x%x", value);
}

void print_cpu(FILE *path)
{
    for (U16 i = 0; i <= FLAGS; i++)
    {
        if (cpu[i] != 0)
        {
            printIdx = 0;
            printIdx = print_location(i, 0, printIdx);

            if (i == FLAGS)
            {
                printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, ": ");
                print_flags(cpu[FLAGS]);
            }
            else
            {
                printIdx += snprintf(printString + printIdx, STRING_BUFFER_SIZE - printIdx, ": %#06x", cpu[i]);
                //printf(";\t%s\n", printString);
            }
            fprintf(path, ";\t%s\n", printString);
        }
    }
}

void print(FILE *path)
{
    fprintf(path, "%s\n", printString);
    printIdx = 0;
}

/* Decoding */

U16 read_value(Width width, Width signExtend)
{
    U8 byte = instruction[instructionIdx++];
    U16 value;

    if (width == BYTE && signExtend == SIGN_EXTEND)
    {
        value = (byte & 0x80) ? (0xFF00 | byte) : (0x0000 | byte);
    }
    else if (width == BYTE)
    {
        value = 0x0000 | byte;
    }
    else if (width == WORD)
    {
        value = byte;
        byte = instruction[instructionIdx++];
        value = (value & 0x00FF) | (byte << 8); 
    }

    return value;
}

#define MAX_LABELS 128
U16 numLabels;
U16 jumpLabels[MAX_LABELS];

void read_jump(Width width)
{
    I16 offset = (I16)read_value(width, SIGN_EXTEND);
    dstValue = cpu[IP] + instructionIdx + offset;

    /*
    U8 found = 0;
    for (U16 i = 0; i < numLabels; i++)
    {
        if (dst == jumpLabels[i])
        {
            found = 1;
        }
    }

    if (!found)
    {
        jumpLabels[numLabels++] = dst;
    }
    */
}

void mod_rm(Width w, Direction direction, DecodeFlag flag)
{
    width = w;
    U8 byte = instruction[instructionIdx++];

    U8 mod = (byte & 0xC0) >> 6;
    U8 aux = (byte & 0x38) >> 3;
    U8 rm = byte & 0x07;

    Location reg_mem = mod == 3 ? regTable[width][rm] : effectiveAddressTable[mod][rm];
    Location aux_loc;

    if (flag == DECODE_REG)
    {
        aux_loc = regTable[width][aux];
    }
    else if (flag == DECODE_SR)
    {
        aux_loc = srTable[aux];
    }
    else if (flag == DECODE_OP_IMMED)
    {
        if (aux == 0) { mnemonic = ADD; }
        else if (aux == 5) { mnemonic = SUB; }
        else if (aux == 7) { mnemonic = CMP; }
    }

    if (direction == FROM_CPU)
    {
        dst = reg_mem;
        if (reg_mem == DIRECT_ADDRESS)
        {
            dstValue = read_value(WORD, NO_SIGN_EXTEND);
        }
        else if (reg_mem > EA_BX && reg_mem < BX_SI_D16)
        {
            dstValue = read_value(BYTE, SIGN_EXTEND);
        }
        else if (reg_mem > BX_D8 && reg_mem < DIRECT_ADDRESS)
        {
            dstValue = read_value(WORD, NO_SIGN_EXTEND);
        }
        
        src = aux_loc;
    }
    else if (direction == TO_CPU)
    {
        src = reg_mem;
        if (reg_mem == DIRECT_ADDRESS)
        {
            srcValue = read_value(width, NO_SIGN_EXTEND);
        }
        else if (reg_mem > EA_BX && reg_mem < BX_SI_D16)
        {
            srcValue = read_value(BYTE, SIGN_EXTEND);
        }
        else if (reg_mem > BX_D8 && reg_mem < DIRECT_ADDRESS)
        {
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
        }

        dst = aux_loc;
    }
    else if (direction == IMMEDIATE_RM)
    {
        dst = reg_mem;
        if (reg_mem == DIRECT_ADDRESS)
        {
            dstValue = read_value(width, NO_SIGN_EXTEND);
        }
        else if (reg_mem > EA_BX && reg_mem < BX_SI_D16)
        {
            dstValue = read_value(BYTE, SIGN_EXTEND);
        }
        else if (reg_mem > BX_D8 && reg_mem < DIRECT_ADDRESS)
        {
            dstValue = read_value(WORD, NO_SIGN_EXTEND);
        }
    }
}

void decode(void)
{
    instruction = &memory[cpu[IP]];
    instructionIdx = 0;
    U8 byte = instruction[instructionIdx++];

    memcpy(cpuSnapshot, cpu, sizeof(U16) * (FLAGS + 1));

    switch (byte)
    {
        /* ADD reg/rm -> reg/rm */
        case 0x00:
        {
            mnemonic = ADD;
            mod_rm(BYTE, FROM_CPU, DECODE_REG);
        }
        break;

        case 0x01:
        {
            mnemonic = ADD;
            mod_rm(WORD, FROM_CPU, DECODE_REG);
        }
        break;

        case 0x02:
        {
            mnemonic = ADD;
            mod_rm(BYTE, TO_CPU, DECODE_REG);
        }
        break;

        case 0x03:
        {
            mnemonic = ADD;
            mod_rm(WORD, TO_CPU, DECODE_REG);
        }
        break;

        /* ADD immediate -> accumulator (AL/AX) */
        case 0x04:
        {
            mnemonic = ADD;
            dst = AL;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0x05:
        {
            mnemonic = ADD;
            dst = AX;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            width = WORD;
        }
        break;

        /* SUB reg/rm -> reg/rm */
        case 0x28:
        {
            mnemonic = SUB;
            mod_rm(BYTE, FROM_CPU, DECODE_REG);
        }
        break;

        case 0x29:
        {
            mnemonic = SUB;
            mod_rm(WORD, FROM_CPU, DECODE_REG);
        }
        break;

        case 0x2A:
        {
            mnemonic = SUB;
            mod_rm(BYTE, TO_CPU, DECODE_REG);
        }
        break;

        case 0x2B:
        {
            mnemonic = SUB;
            mod_rm(WORD, TO_CPU, DECODE_REG);
        }
        break;

        /* SUB immediate -> accumulator (AL/AX) */
        case 0x2C:
        {
            mnemonic = SUB;
            dst = AL;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0x2D:
        {
            mnemonic = SUB;
            dst = AX;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            width = WORD;
        }
        break;
        
        /* CMP reg/rm -> reg/rm */
        case 0x38:
        {
            mnemonic = CMP;
            mod_rm(BYTE, FROM_CPU, DECODE_REG);
        }
        break;

        case 0x39:
        {
            mnemonic = CMP;
            mod_rm(WORD, FROM_CPU, DECODE_REG);
        }
        break;

        case 0x3A:
        {
            mnemonic = CMP;
            mod_rm(BYTE, TO_CPU, DECODE_REG);
        }
        break;

        case 0x3B:
        {
            mnemonic = CMP;
            mod_rm(WORD, TO_CPU, DECODE_REG);
        }
        break;

        /* CMP immediate -> accumulator (AL/AX) */
        case 0x3C:
        {
            mnemonic = CMP;
            dst = AL;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0x3D:
        {
            mnemonic = CMP;
            dst = AX;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            width = WORD;
        }
        break;

        /* Conditional jumps */
        case 0x70:
        {
            mnemonic = JO;
            read_jump(BYTE);
        }
        break;

        case 0x71:
        {
            mnemonic = JNO;
            read_jump(BYTE);
        }
        break;

        case 0x72:
        {
            mnemonic = JB;
            read_jump(BYTE);
        }
        break;

        case 0x73:
        {
            mnemonic = JNB;
            read_jump(BYTE);
        }
        break;

        case 0x74:
        {
            mnemonic = JZ;
            read_jump(BYTE);
        }
        break;

        case 0x75:
        {
            mnemonic = JNZ;
            read_jump(BYTE);
        }
        break;

        case 0x76:
        {
            mnemonic = JBE;
            read_jump(BYTE);
        }
        break;

        case 0x77:
        {
            mnemonic = JA;
            read_jump(BYTE);
        }
        break;

        case 0x78:
        {
            mnemonic = JS;
            read_jump(BYTE);
        }
        break;

        case 0x79:
        {
            mnemonic = JNS;
            read_jump(BYTE);
        }
        break;

        case 0x7A:
        {
            mnemonic = JP;
            read_jump(BYTE);
        }
        break;

        case 0x7B:
        {
            mnemonic = JNP;
            read_jump(BYTE);
        }
        break;

        case 0x7C:
        {
            mnemonic = JL;
            read_jump(BYTE);
        }
        break;

        case 0x7D:
        {
            mnemonic = JNL;
            read_jump(BYTE);
        }
        break;

        case 0x7E:
        {
            mnemonic = JLE;
            read_jump(BYTE);
        }
        break;

        case 0x7F:
        {
            mnemonic = JG;
            read_jump(BYTE);
        }
        break;

        /* Arithmetic: immediate -> rm */
        case 0x80:
        {
            src = IMMEDIATE;
            mod_rm(BYTE, IMMEDIATE_RM, DECODE_OP_IMMED);
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0x81:
        {
            src = IMMEDIATE;
            mod_rm(WORD, IMMEDIATE_RM, DECODE_OP_IMMED);
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            width = WORD;
        }
        break;

        case 0x82:  /* functionally identical to 0x80, probably not used */
        {
            src = IMMEDIATE;
            mod_rm(BYTE, IMMEDIATE_RM, DECODE_OP_IMMED);
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0x83:
        {
            src = IMMEDIATE;
            mod_rm(WORD, IMMEDIATE_RM, DECODE_OP_IMMED);
            srcValue = read_value(BYTE, SIGN_EXTEND);
            width = WORD;
        }
        break;
        
        /* MOV reg/rm -> reg/rm */
        case 0x88:
        {
            mnemonic = MOV;
            mod_rm(BYTE, FROM_CPU, DECODE_REG);
        }
        break;

        case 0x89:
        {
            mnemonic = MOV;
            mod_rm(WORD, FROM_CPU, DECODE_REG);
        }
        break;
        
        case 0x8A:
        {
            mnemonic = MOV;
            mod_rm(BYTE, TO_CPU, DECODE_REG);
        }
        break;

        case 0x8B:
        {
            mnemonic = MOV;
            mod_rm(WORD, TO_CPU, DECODE_REG);
        }
        break;

        /* MOV sr <-> rm */
        case 0x8C:
        {
            mnemonic = MOV;
            mod_rm(WORD, FROM_CPU, DECODE_SR);
        }
        break;

        case 0x8E:
        {
            mnemonic = MOV;
            mod_rm(WORD, TO_CPU, DECODE_SR);
        }
        break;

        /* MOV accumulator (AL/AX) <-> memory */
        case 0xA0:
        {
            mnemonic = MOV;
            dst = AL;
            src = DIRECT_ADDRESS;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0xA1:
        {
            mnemonic = MOV;
            dst = AX;
            src = DIRECT_ADDRESS;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            width = WORD;
        }
        break;

        case 0xA2:
        {
            mnemonic = MOV;
            src = AL;
            dst = DIRECT_ADDRESS;
            dstValue = read_value(WORD, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0xA3:
        {
            mnemonic = MOV;
            src = AX;
            dst = DIRECT_ADDRESS;
            dstValue = read_value(WORD, NO_SIGN_EXTEND);
            width = WORD;
        }
        break;

        /* MOV immediate -> reg */
        case 0xB0:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            dst = AL;
            width = BYTE;
        }
        break;

        case 0xB1:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            dst = CL;
            width = BYTE;
        }
        break;

        case 0xB2:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            dst = DL;
            width = BYTE;
        }
        break;

        case 0xB3:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            dst = BL;
            width = BYTE;
        }
        break;

        case 0xB4:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            dst = AH;
            width = BYTE;
        }
        break;

        case 0xB5:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            dst = CH;
            width = BYTE;
        }
        break;

        case 0xB6:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            dst = DH;
            width = BYTE;
        }
        break;

        case 0xB7:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            dst = BH;
            width = BYTE;
        }
        break;

        case 0xB8:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            dst = AX;
            width = WORD;
        }
        break;

        case 0xB9:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            dst = CX;
            width = WORD;
        }
        break;

        case 0xBA:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            dst = DX;
            width = WORD;
        }
        break;

        case 0xBB:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            dst = BX;
            width = WORD;
        }
        break;

        case 0xBC:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            dst = SP;
            width = WORD;
        }
        break;

        case 0xBD:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            dst = BP;
            width = WORD;
        }
        break;

        case 0xBE:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            dst = SI;
            width = WORD;
        }
        break;
    
        case 0xBF:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            dst = DI;
            width = WORD;
        }
        break;

        /* MOV immediate -> rm */
        case 0xC6:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            mod_rm(BYTE, IMMEDIATE_RM, DECODE_NONE);
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0xC7:
        {
            mnemonic = MOV;
            src = IMMEDIATE;
            mod_rm(WORD, IMMEDIATE_RM, DECODE_NONE);
            srcValue = read_value(WORD, NO_SIGN_EXTEND);
            width = WORD;
        }
        break;

        /* Conditional loops */

        case 0xE0:
        {
            mnemonic = LOOPNZ;
            read_jump(BYTE);
        }
        break;

        case 0xE1:
        {
            mnemonic = LOOPZ;
            read_jump(BYTE);
        }
        break;

        case 0xE2:
        {
            mnemonic = LOOP;
            read_jump(BYTE);
        }
        break;

        case 0xE3:
        {
            mnemonic = JCXZ;
            read_jump(BYTE);
        }
        break;

        /* Input and Output */
        case 0xE4:
        {
            mnemonic = IN;
            dst = AL;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0xE5:
        {
            mnemonic = IN;
            dst = AX;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = WORD;
        }
        break;

        case 0xE6:
        {
            mnemonic = OUT;
            dst = AL;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = BYTE;
        }
        break;

        case 0xE7:
        {
            mnemonic = OUT;
            dst = AX;
            src = IMMEDIATE;
            srcValue = read_value(BYTE, NO_SIGN_EXTEND);
            width = WORD;
        }
        break;
    }

    cpu[IP] += instructionIdx;
//    print_instruction();
}

/* Execution */

U16 check_flag(Flag flag)
{
    return ((U16)1 << flag) & cpu[FLAGS];
}

void set_flag(Flag flag)
{
    cpu[FLAGS] = ((U16)1 << flag) | cpu[FLAGS];
}

void clear_flag(Flag flag)
{
    cpu[FLAGS] = ~((U16)1 << flag) & cpu[FLAGS];
}

U8 check_parity(U16 value)
{
    U8 lowByte = (U8)value;
    U8 count = 0;

    for (U16 i = 0; i < 8; i++)
    {
        if (((U8)1 << i) & lowByte)
        {
            count++;
        }
    }

    return count % 2 == 0 ? 1 : 0;
}

U8 *fetch_mem(U16 idx)
{
    /* NOTE: segmented addressing not yet implemented */
    return memory + idx;
}

U8 *fetch_location(Location location, U16 value)
{
    U8 *ptr;

    switch (location)
    {
        case AX:
        case BX:
        case CX:
        case DX:
        case SP:
        case BP:
        case SI:
        case DI:
        case CS:
        case DS:
        case SS:
        case ES:
        case IP:
            ptr = (U8 *)&cpu[location];
        break;
        case AL:
        case BL:
        case CL:
        case DL:
            ptr = (U8 *)&cpu[location - AL];
        break;

        case AH:
        case BH:
        case CH:
        case DH:
            ptr = (U8 *)(&cpu[location - AH]) + 1;
        break;

        case BX_SI:
            ptr = fetch_mem(cpu[BX] + cpu[SI]);
        break;

        case BX_DI:
            ptr = fetch_mem(cpu[BX] + cpu[DI]);
        break;

        case BP_SI:
            ptr = fetch_mem(cpu[BP] + cpu[SI]);
        break;

        case BP_DI:
            ptr = fetch_mem(cpu[BP] + cpu[DI]);
        break;

        case EA_SI:
            ptr = fetch_mem(cpu[SI]);
        break;

        case EA_DI:
            ptr = fetch_mem(cpu[DI]);
        break;

        case EA_BX:
            ptr = fetch_mem(cpu[BX]);
        break;

        case BX_SI_D8:
            ptr = fetch_mem(cpu[BX] + cpu[SI] + value);
        break;

        case BX_DI_D8:
            ptr = fetch_mem(cpu[BX] + cpu[DI] + value);
        break;

        case BP_SI_D8:
            ptr = fetch_mem(cpu[BP] + cpu[SI] + value);
        break;

        case BP_DI_D8:
            ptr = fetch_mem(cpu[BP] + cpu[DI] + value);
        break;

        case SI_D8:
            ptr = fetch_mem(cpu[SI] + value);
        break;

        case DI_D8:
            ptr = fetch_mem(cpu[DI] + value);
        break;

        case BP_D8:
            ptr = fetch_mem(cpu[BP] + value);
        break;

        case BX_D8:
            ptr = fetch_mem(cpu[BX] + value);
        break;

        case BX_SI_D16:
            ptr = fetch_mem(cpu[BX] + cpu[SI] + value);
        break;

        case BX_DI_D16:
            ptr = fetch_mem(cpu[BX] + cpu[DI] + value);
        break;

        case BP_SI_D16:
            ptr = fetch_mem(cpu[BP] + cpu[SI] + value);
        break;

        case BP_DI_D16:
            ptr = fetch_mem(cpu[BP] + cpu[DI] + value);
        break;

        case SI_D16:
            ptr = fetch_mem(cpu[SI] + value);
        break;

        case DI_D16:
            ptr = fetch_mem(cpu[DI] + value);
        break;

        case BP_D16:
            ptr = fetch_mem(cpu[BP] + value);
        break;

        case BX_D16:
            ptr = fetch_mem(cpu[BX] + value);
        break;

        case DIRECT_ADDRESS:
            ptr = fetch_mem(value);
        break;

        case FLAGS:
        case IMMEDIATE:
            ptr = NULL;
        break;
    }

    return ptr;
}

    /*
    AX, BX, CX, DX, SP, BP, SI, DI, CS, DS, SS, ES, IP, FLAGS,
    AL, AH, BL, BH, CL, CH, DL, DH,
    BX_SI, BX_DI, BP_SI, BP_DI, EA_SI, EA_DI, EA_BX,
    BX_SI_D8, BX_DI_D8, BP_SI_D8, BP_DI_D8, SI_D8, DI_D8, BP_D8, BX_D8,
    BX_SI_D16, BX_DI_D16, BP_SI_D16, BP_DI_D16, SI_D16, DI_D16, BP_D16, BX_D16,
    DIRECT_ADDRESS, IMMEDIATE,
    */

U16 read_location(LocationPtr locationp)
{
    Location location = locationp == DST_LOCATION ? dst : src;
    U16 value = locationp == DST_LOCATION ? dstValue : srcValue;
    U8 *ptr = fetch_location(location, value);

    if (ptr)
    {
        memcpy(&value, ptr, width + 1);
    }

    /*
    if (location <= FLAGS)
    {
        value = *(U16 *)ptr;
    }
    else if (location <= DL)
    {
        value = 0x0000 | (*ptr);
    }
    else if (location <= DIRECT_ADDRESS)
    {
        value = 0x0000 | (*ptr);
        
        if (width == WORD)
        {
            ptr++;
            value = (value & 0x00FF) | ((*ptr) << 8); 
        }
    }
    else if (location == IMMEDIATE)
    {
    }
    */

    return value;
}

void write_location(LocationPtr locationp, U16 put)
{
    Location location = locationp == DST_LOCATION ? dst : src;
    U16 value = locationp == DST_LOCATION ? dstValue : srcValue;
    U8 *ptr = fetch_location(location, value);

    //print_reg_transition1(location, ptr);
    memcpy(ptr, &put, width + 1);
    //print_reg_transition2(location, ptr);

    /*
    if (location <= FLAGS)
    {
        print_reg_transition1(location, ptr);
        memcpy(ptr, &put, width + 1);
        print_reg_transition2(location, ptr);
    }
    else if (location <= DL)
    {
        print_reg_transition1(location, ptr);
        memcpy(ptr, (U8 *)&put, width + 1);
        print_reg_transition2(location, ptr);
    }
    else if (location <= DIRECT_ADDRESS)
    {
        memcpy(ptr, (U8 *)&ptr + 1, 1);

        if (width == WORD)
        { 
            memcpy(ptr + 1, ptr, 1);
        }
    }
    */
}

/*
    JZ, JL, JLE, JB, JBE, JP, JO, JS, JNZ, JNL, JG, JNB, JA, JNP, JNO, JNS,
    LOOP, LOOPZ, LOOPNZ, JCXZ,
    MOV, ADD, SUB, CMP
*/

void exec_transfer(void)
{
        U16 srcOperand = read_location(SRC_LOCATION);
        U16 dstOperand = read_location(DST_LOCATION);
        U16 flagsBefore = cpu[FLAGS];
        U16 shift = width == BYTE ? 7 : 15;
        U16 srcSign = ((U16)1 << shift) & srcOperand;
        U16 dstSign = ((U16)1 << shift) & dstOperand;
        U16 result, resultSign;

        if (mnemonic == MOV)
        {
            write_location(DST_LOCATION, srcOperand);
            return;
        }
        else if (mnemonic == ADD)
        {
            result = srcOperand + dstOperand;
            write_location(DST_LOCATION, result);

            resultSign = ((U16)1 << shift) & result;

            if (result < srcOperand)
            {
                set_flag(CF);
            }
            else
            {
                clear_flag(CF);
            }
            if (((srcOperand & 0x0F) + (dstOperand & 0x0F)) > 0x0F)
            {
                set_flag(AF);
            }
            else
            {
                clear_flag(AF);
            }
            if ((srcSign == dstSign) && (dstSign != resultSign))
            {
                set_flag(OF);
            }
            else
            {
                clear_flag(OF);
            }
        }
        else if (mnemonic == SUB)
        {
            result = dstOperand - srcOperand;
            write_location(DST_LOCATION, result);

            resultSign = ((U16)1 << shift) & result;

            if (srcOperand > dstOperand)
            {
                set_flag(CF);
            }
            else
            {
                clear_flag(CF);
            }
            if ((srcOperand & 0x0F) > (dstOperand & 0x0F))
            {
                set_flag(AF);
            }
            else
            {
                clear_flag(AF);
            }
            if ((srcSign != dstSign) && (dstSign != resultSign))
            {
                set_flag(OF);
            }
            else
            {
                clear_flag(OF);
            }
        }
        else if (mnemonic == CMP)
        {
            result = dstOperand - srcOperand;

            resultSign = ((U16)1 << shift) & result;

            if (srcOperand > dstOperand)
            {
                set_flag(CF);
            }
            else
            {
                clear_flag(CF);
            }
            if ((srcOperand & 0x0F) > (dstOperand & 0x0F))
            {
                set_flag(AF);
            }
            else
            {
                clear_flag(AF);
            }
            if ((srcSign != dstSign) && (dstSign != resultSign))
            {
                set_flag(OF);
            }
            else
            {
                clear_flag(OF);
            }
        }

        if (resultSign)
        {
            set_flag(SF);
        }
        else
        {
            clear_flag(SF);
        }

        if (result == 0)
        {
            set_flag(ZF);
        }
        else
        {
            clear_flag(ZF);
        }

        if (check_parity(result))
        {
            set_flag(PF);
        }
        else
        {
            clear_flag(PF);
        }

        //print_flags_transition(flagsBefore, cpu[FLAGS]);
}

void execute(void)
{
    U16 srcOperand, dstOperand;

    switch (mnemonic)
    {
        /* TABLE 2-15 for conditional jumps */
        case JZ:
        {
            if (check_flag(ZF))
            {
                cpu[IP] = dstValue;
            }
        }
        break;

        case JL:
        {
            if (check_flag(SF) != check_flag(OF))
            {
                cpu[IP] = dstValue;
            }
        }
        break;

        case JLE:
        break;

        case JB:
        {
            if (check_flag(CF))
            {
                cpu[IP] = dstValue;
            }
        }
        break;

        case JBE:
        break;

        case JP:
        {
            if (check_flag(PF))
            {
                cpu[IP] = dstValue;
            }
        }
        break;

        case JO:
        break;

        case JS:
        break;

        case JNZ:
        {
            if (!check_flag(ZF))
            {
                cpu[IP] = dstValue;
            }
        }
        break;
        
        case JNL:
        break;

        case JG:
        break;

        case JNB:
        break;

        case JA:
        break;

        case JNP:
        break;

        case JNO:
        break;

        case JNS:
        break;

        case LOOP:
        break;

        case LOOPZ:
        break;

        case LOOPNZ:
        {
            cpu[CX] -= 1;
            if (!check_flag(ZF) && cpu[CX] != 0)
            {
                cpu[IP] = dstValue;
            }
        }
        break;

        case JCXZ:
        break;

        case MOV:
        {
            exec_transfer();
        }
        break;

        case ADD:
        {
            exec_transfer();
        }
        break;

        case SUB:
        {
            exec_transfer();
        }
        break;

        case CMP:
        {
            exec_transfer();
        }
        break;

        case IN:
        {
            write_location(DST_LOCATION, (U16)getc(stdin));
        }
        break;

        case OUT:
        {
            putc(read_location(DST_LOCATION), stdout);
        }
        break;
    }
}

/* Startup */

void load_binary(char *path)
{
    FILE *file = fopen(path, "rb");
    fseek(file, 0, SEEK_END);
    binarySize = ftell(file);
    rewind(file);

    fread(memory, 1, binarySize, file);
    fclose(file);
}

int main(int argc, char *argv[])
{
    U8 d = 0;
    FILE *traceFile = NULL;

    load_binary(argv[argc - 1]);

    if (argc == 3)
    {
        if (strcmp(argv[1], "-d") == 0)
        {
            d = 1;
        }
        else
        {
            traceFile = fopen(argv[1], "a");
            if (!traceFile)
            {
                // TODO: return a usage string
            }
        }

    }

    if (d)
    {
        printf("bits 16\n");
    }

    while (cpu[IP] < binarySize)
    {
        decode();

        if (d)
        {
            print_instruction();
            print(stdout);
            printf("\n");
        }
        else
        {
            execute();
            if (traceFile)
            {
                print_instruction();
                print_cpu_transition();
                print(traceFile);
            }
        }
    }

    if (traceFile)
    {
        printf("\n");
        print_cpu(traceFile);
    }
}

