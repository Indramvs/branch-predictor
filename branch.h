#pragma once
#include <vector>
#include <stdint.h>

using namespace std;

class Branchpredictor{
    public:
    virtual bool predict(uint64_t address)=0;
    virtual void update(uint64_t address, bool actual)=0;
    virtual  ~Branchpredictor()=default;
};

class Bimodal: public Branchpredictor{
    vector<int8_t> historytable;
    uint32_t size;
    public:
    Bimodal(unsigned size);
   
    bool predict(uint64_t address) override;

    void update(uint64_t address, bool actual) override;

};

class Gshare: public Branchpredictor{
    vector<int8_t> historytable;
    uint32_t size;
    uint64_t ghr;
    unsigned ghrmask;
    public:
    Gshare(unsigned size, unsigned ghrbits);

     bool predict(uint64_t address) override;

    void update(uint64_t address, bool actual) override;
};

class Hybrid : public Branchpredictor {
    vector<int8_t> chooser;
    unsigned chooserbits;
    Bimodal bimodal;
    Gshare gshare;
public:
    Hybrid(unsigned chooserbits, unsigned bimodalbits, unsigned gsharebits, unsigned ghrbits);
    bool predict(uint64_t address) override;
    void update(uint64_t address, bool actual) override;
};