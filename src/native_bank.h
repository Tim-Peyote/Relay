#pragma once
#include <stddef.h>
#include <stdint.h>
enum { BANK_DX7, BANK_M1, BANK_JUNO106, BANK_PROPHET5, BANK_OB6, BANK_JUNO60, BANK_JX8P, BANK_D50, BANK_JP8000, BANK_JUPITER, BANK_MINID, BANK_TB303 };
typedef struct {
    int model, slot, length;
    char name[24];
    uint8_t bytes[1024];
} BankProgram;
typedef struct { BankProgram *programs; int count; } NativeBank;
int native_bank_read(NativeBank *bank, const char *path);
int midi_bank_sysex(uint8_t *data,size_t size,size_t *written);
void native_bank_close(NativeBank *bank);
const char *native_model_name(int model);
