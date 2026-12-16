#include "branch.h"

Bimodal::Bimodal(unsigned size):historytable{vector<int8_t>((1u<<size),2)},size(size){
}

bool Bimodal::predict(uint64_t address){
    int index = (address>>2)&((1u<<size)-1);
    return historytable[index]>=2;
}

void Bimodal::update(uint64_t address, bool actual) {
    int index = (address>>2)&((1u<<size)-1);
    if(actual) {
        historytable[index]++;
        if(historytable[index]>=3)historytable[index]=3;
    }
    else{
        historytable[index]--;
        if(historytable[index]<=0)historytable[index]=0;
    }
}


Gshare::Gshare(unsigned size, unsigned ghrbits):historytable{vector<int8_t>((1u<<size),2)},size(size),ghr(0){
    ghrmask = (1u<<ghrbits)-1;
}

bool Gshare::predict(uint64_t address){
    int pc = (address>>2)&((1u<<size)-1);
    int index = pc^(ghr&ghrmask);
    return historytable[index]>=2;
}

void Gshare::update(uint64_t address, bool actual) {
    int pc = (address>>2)&((1u<<size)-1);
    int index = pc^(ghr&ghrmask);
    if(actual) {
        historytable[index]++;
        if(historytable[index]>=3)historytable[index]=3;
    }
    else{
        historytable[index]--;
        if(historytable[index]<=0)historytable[index]=0;
    }
    ghr=ghr<<1;
    ghr|=(int)actual;
}

Hybrid::Hybrid(unsigned chooserbits, unsigned bimodalbits, unsigned gsharebits, unsigned ghrbits)
    : chooser(1u << chooserbits, 1),          // start weakly bimodal
      chooserbits(chooserbits),
      bimodal(bimodalbits),
      gshare(gsharebits, ghrbits) {}

bool Hybrid::predict(uint64_t address) {
    unsigned index = (address >> 2) & ((1u << chooserbits) - 1);
    if (chooser[index] >= 2) return gshare.predict(address);
    return bimodal.predict(address);
}

void Hybrid::update(uint64_t address, bool actual) {
    unsigned index = (address >> 2) & ((1u << chooserbits) - 1);

    // 1. Both predictions, using the old gshare history
    bool bimodalcorrect = (bimodal.predict(address) == actual);
    bool gsharecorrect  = (gshare.predict(address)  == actual);

    // 2. Train the chooser only when they disagree
    if (gsharecorrect && !bimodalcorrect) {
        if (chooser[index] < 3) chooser[index]++;
    } else if (bimodalcorrect && !gsharecorrect) {
        if (chooser[index] > 0) chooser[index]--;
    }

    // 3. Update both predictors (gshare shifts its history here, so this goes last)
    bimodal.update(address, actual);
    gshare.update(address, actual);
}