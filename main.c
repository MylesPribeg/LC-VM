#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/termios.h>
#include <sys/mman.h>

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

enum
{
    TRAP_GETC = 0x20,  // get character from keyboard, not echoed onto the terminal
    TRAP_OUT = 0x21,   // output a character
    TRAP_PUTS = 0x22,  // output a word string
    TRAP_IN = 0x23,    // get character from keyboard, echoed onto the terminal
    TRAP_PUTSP = 0x24, // output a byte string
    TRAP_HALT = 0x25   // halt the program
};

//MMAPed registers
enum
{
    KBR_S = 0xFE00, // keyboard status
    KBR_D = 0xFE02  // keyboard data
};

#define MEMORY_MAX 65336 // 64 KB RAM
uint16_t memory[MEMORY_MAX];
uint16_t reg[REG_COUNT];

//VM Helper Functions
int read_file(const char* path);
void read_program_file(FILE* file);
uint16_t swap16(uint16_t val);
uint16_t sign_extend(uint16_t val, int bit_count);
void update_cond(uint16_t r);
void mem_write(uint16_t addr, uint16_t val);
uint16_t mem_read(uint16_t addr);

// Other functions for keyboard input
struct termios original_tio;
void disable_input_buffering();
void restore_input_buffering();
uint16_t check_key();
void handle_interrupt(int signal);

int main(int argc, const char* argv[])
{
    // handle input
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
    // set terminal settings
    signal(SIGINT, handle_interrupt);
    disable_input_buffering();

    // start VM
    reg[COND] =  FL_ZRO; // one condition flag must be set

    const uint16_t PC_START = 0x3000;
    reg[PC] = PC_START;

    int running = 1;
    while(running)
    {
        uint16_t instr = mem_read(reg[PC]);
        reg[PC]++;
        uint16_t op = instr >> 12;

        switch(op)
        {
            case OP_ADD:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;  // DR (dest register)
                    uint16_t r1 = (instr >> 6) & 0x7;  // SR1 (first operand)
                    uint16_t imm = (instr >> 5) & 0x1; // in immediate mode?

                    if(imm)
                    {
                        uint16_t imm_val = sign_extend(instr & 0x1F, 5);
                        reg[r0] = reg[r1] + imm_val;
                    } else {
                        uint16_t r2 = instr & 0x7;
                        reg[r0] = reg[r1] + reg[r2];  
                    }
                    update_cond(r0);
                }
                break;
            case OP_AND:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;  
                    uint16_t r1 = (instr >> 6) & 0x7;  
                    uint16_t imm = (instr >> 5) & 0x1; 

                    if(imm)
                    {
                        uint16_t imm_val = sign_extend(instr & 0x1F, 5);
                        reg[r0] = reg[r1] & imm_val;
                    } else {
                        uint16_t r2 = instr & 0x7;
                        reg[r0] = reg[r1] & reg[r2];  
                    }
                    update_cond(r0);
                }
                break;
            case OP_NOT:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;
                    uint16_t r1 = (instr >> 6) & 0x7;

                    reg[r0] = ~reg[r1];
                    update_cond(r0);
                }
                break;

            case OP_BR:
                {               
                    uint16_t pc_offset = sign_extend(instr & 0x1FF, 9);
                    uint16_t cond_flag = (instr >> 9) & 0x7;
                    if (cond_flag & reg[COND])
                    {
                        reg[PC] += pc_offset;
                    }
                }
                break;

            case OP_JMP: // also handles RET instruction
                {
                    uint16_t r1 = (instr >> 6) & 0x7;
                    reg[PC] = reg[r1];
                }
                break;

            case OP_JSR:
                {
                    uint16_t is_jsr_instr = (instr >> 11) & 1;
                    reg[GPR7] = reg[PC];
                    if (is_jsr_instr)
                    {
                        uint16_t pc_offset = sign_extend(instr & 0x7FF, 11);
                        reg[PC] += pc_offset;
                    }
                    else // JSRR
                    {
                        uint16_t r1 = (instr >> 6) & 0x7;
                        reg[PC] = reg[r1];
                    }
                }
                break;

            case OP_LD:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;
                    uint16_t pc_offset = sign_extend(instr & 0x1FF, 9);
                    reg[r0] = mem_read(reg[PC] + pc_offset);
                    update_cond(r0);
                }
                break;

            case OP_LDI:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;
                    uint16_t pc_offset = sign_extend(instr & 0x1FF, 9);
                    reg[r0] = mem_read(mem_read(reg[PC] + pc_offset));
                    update_cond(r0);
                }
                break;

            case OP_LDR:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;
                    uint16_t r1 = (instr >> 6) & 0x7;
                    uint16_t offset = sign_extend(instr & 0x3F, 6);
                    reg[r0] = mem_read(reg[r1] + offset);
                    update_cond(r0);
                }
                break;

            case OP_LEA:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;
                    uint16_t pc_offset = sign_extend(instr & 0x1FF, 9);
                    reg[r0] = reg[PC] + pc_offset;
                    update_cond(r0);
                }
                break;

            case OP_ST:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;
                    uint16_t pc_offset = sign_extend(instr & 0x1FF, 9);
                    mem_write(reg[PC] + pc_offset, reg[r0]);
                }
                break;

            case OP_STI:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;
                    uint16_t pc_offset = sign_extend(instr & 0x1FF, 9);
                    mem_write(mem_read(reg[PC] + pc_offset), reg[r0]);
                }
                break;

            case OP_STR:
                {
                    uint16_t r0 = (instr >> 9) & 0x7;
                    uint16_t r1 = (instr >> 6) & 0x7;
                    uint16_t offset = sign_extend(instr & 0x3F, 6);
                    mem_write(reg[r1] + offset, reg[r0]);
                }
                break;

            case OP_TRAP: // typically these would be implemented in assembly. That's why program beings at 0x3000.
                {         // but there is no requirement to, so they will be implemented here
                    reg[GPR7] = reg[PC];

                    switch (instr & 0xFF)
                    {
                        case TRAP_GETC:
                            {
                                reg[GPR0] = (uint16_t)getchar();
                                update_cond(GPR0);
                            }    
                            break;
                        case TRAP_OUT:
                            {
                                putc((char)reg[GPR0], stdout);
                                fflush(stdout);
                            }    
                            break;
                        case TRAP_PUTS:
                            {
                                uint16_t* c = memory + reg[GPR0];
                                while (*c)
                                {
                                    putc((char)*c, stdout);
                                    ++c;
                                }
                                fflush(stdout);
                            }
                            break;
                        case TRAP_IN:
                            {
                                printf("Enter a character: ");
                                char c = getchar();
                                putc(c, stdout);
                                fflush(stdout);
                                reg[GPR0] = (uint16_t)c;
                                update_cond(GPR0);
                            }    
                            break;
                        case TRAP_PUTSP:
                            {
                                uint16_t* c = memory + reg[GPR0];
                                while (*c)
                                {
                                    char char1 = (*c) & 0xFF;
                                    putc(char1, stdout);
                                    char char2 = (*c) >> 8;
                                    if (char2) putc(char2, stdout);
                                    ++c;
                                }
                                fflush(stdout);
                            }    
                            break;
                        case TRAP_HALT:
                            {
                                puts("HALT");
                                fflush(stdout);
                                running = 0;
                            }    
                            break;
                    }
                }
                break;
            case OP_RES:
            case OP_RTI:
            default:
                break;
        }
    }

    //Restore terminal settings
    restore_input_buffering();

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

uint16_t sign_extend(uint16_t val, int bit_count)
{
    if ((val >> (bit_count - 1)) & 1) {
        val |= (0xFFFF << bit_count);
    }
    return val;
}

void update_cond(uint16_t r)
{
    if (reg[r] == 0)
    {
        reg[COND] = FL_ZRO;
    }
    else if (reg[r] >> 15) // a 1 in the left-most bit means negative
    {
        reg[COND] = FL_NEG;
    }
    else
    {
        reg[COND] = FL_POS;
    }
}
void mem_write(uint16_t addr, uint16_t val)
{
    memory[addr] = val;
}

uint16_t mem_read(uint16_t addr)
{
    if (addr == KBR_S)
    {
        if (check_key())
        {
            memory[KBR_S] = (1 << 15);
            memory[KBR_D] = getchar();
        }
        else
        {
            memory[KBR_S] = 0;
        }
    }
    return memory[addr];
}

// Other functions for keyboard input
void disable_input_buffering()
{
    tcgetattr(STDIN_FILENO, &original_tio);
    struct termios new_tio = original_tio;
    new_tio.c_lflag &= ~ICANON & ~ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &new_tio);
}

void restore_input_buffering()
{
    tcsetattr(STDIN_FILENO, TCSANOW, &original_tio);
}

uint16_t check_key()
{
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);

    struct timeval timeout;
    timeout.tv_sec = 0;
    timeout.tv_usec = 0;
    return select(1, &readfds, NULL, NULL, &timeout) != 0;
}

void handle_interrupt(int signal)
{
    restore_input_buffering();
    printf("\n");
    exit(-2);
}