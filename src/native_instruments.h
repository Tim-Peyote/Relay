#pragma once
#include "relay.h"
#include "native_bank.h"

int native_apply(Project *p,int patch,const BankProgram *program);
int native_uses_modeled_pcm(const BankProgram *program);
int native_playable(const BankProgram *program);
int native_engine_for(int model);
extern NativeBank instrument_bank;
extern int instrument_bank_row;
