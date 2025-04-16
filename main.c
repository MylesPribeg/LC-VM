#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

//registers
enum
{
    GPR0 = 0,
    GPR1,
    GPR2,
    GPR3,
    GPR4,
    GPR5,
    GPR6,
    GPR7,
    PC,
    COND,
    REG_COUNT
};

enum
{
    OP_BR = 0, // branch 
    OP_ADD,    // add  
    OP_LD,     // load 
    OP_ST,     // store 
    OP_JSR,    // jump register 
    OP_AND,    // bitwise and 
    OP_LDR,    // load register 
    OP_STR,    // store register 
    OP_RTI,    // unused 
    OP_NOT,    // bitwise not 
    OP_LDI,    // load indirect 
    OP_STI,    // store indirect 
    OP_JMP,    // jump 
    OP_RES,    // reserved (unused) 
    OP_LEA,    // load effective address 
    OP_TRAP    // execute trap 
};

// condition flags (signal sign of prev calc)
enum
{
    FL_POS = 1 << 0,    // positive
    FL_ZRO = 1 << 1,    // zero
    FL_NEG = 1 << 2     // negative
};

#define MEMORY_MAX 65336 // 64 KB RAM
uint16_t memory[MEMORY_MAX];
uint16_t reg[REG_COUNT];

int read_file(const char* path);
void read_program_file(FILE* file);
uint16_t swap16(uint16_t val);

int main(int argc, const char* argv[])
{
    //handle input
    if (argc < 2)
    {
        printf("vm [program-file1] ...\n");
    }
    for(int i = 1; i < argc; i++)
    {
        if(!read_file(argv[i]))
        {
            printf("Failed to load file: %s\n", argv[i]);
            exit(1);
        }
    }

    //start VM
    reg[COND] =  FL_ZRO; // one condition flag must be set

    const uint16_t PC_START = 0x3000;
    reg[PC] = PC_START;

    int running = 1;
    while(running)
    {
        uint16_t instr = memory[reg[PC]];
        reg[PC]++;
        uint16_t op = instr >> 12;

        switch(op)
        {
            case OP_ADD:
                
                break;
            case OP_AND:
                
                break;
            case OP_NOT:
                
                break;
            case OP_BR:
            
                break;
            case OP_JMP:
                
                break;
            case OP_JSR:
                
                break;
            case OP_LD:
            
                break;
            case OP_LDI:
                
                break;
            case OP_LDR:
                
                break;
            case OP_LEA:
                printf("called LEA\n");
                break;
            case OP_ST:
            
                break;
            case OP_STI:
                
                break;
            case OP_STR:
                
                break;
            case OP_TRAP:
                
                break;
            case OP_RES:
            case OP_RTI:
            default:
                break;
        }
    }

}


void read_program_file(FILE* file)
{
    // origin is where in memory to place the program
    uint16_t origin;
    fread(&origin, sizeof(origin), 1, file);
    origin = swap16(origin);

    uint16_t max_read = MEMORY_MAX - origin;
    uint16_t* p = memory + origin;
    size_t read = fread(p, sizeof(uint16_t), max_read, file);

    // swap to little endian
    while (read-- > 0)
    {
        *p = swap16(*p);
        ++p;
    }
}

int read_file(const char* path)
{
    FILE* file = fopen(path, "rb");
    if (!file) { return 0; };
    read_program_file(file);
    fclose(file);
    return 1;
}

uint16_t swap16(uint16_t val)
{
    return (val << 8) | (val >> 8);
}
