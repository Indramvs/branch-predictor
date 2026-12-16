#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "branch.h"

static void usage(const char* prog) {
    std::cerr << "usage:\n"
              << "  " << prog << " bimodal <m> <tracefile>\n"
              << "  " << prog << " gshare  <m> <h> <tracefile>\n"
              << "  " << prog << " hybrid  <k> <m_bimodal> <m_gshare> <h> <tracefile>\n"
              << "  m, k = index bits (1-28), h = history bits (0 to m of gshare)\n";
}

// Parse an unsigned number and check that it is within [lo, hi]
static unsigned parseBits(const std::string& s, const std::string& name,
                          unsigned lo, unsigned hi) {
    size_t pos = 0;
    unsigned long v = 0;
    try {
        v = std::stoul(s, &pos);
    } catch (const std::exception&) {
        throw std::invalid_argument(name + " must be a number, got '" + s + "'");
    }
    if (pos != s.size())
        throw std::invalid_argument(name + " must be a number, got '" + s + "'");
    if (v < lo || v > hi)
        throw std::out_of_range(name + " must be between " + std::to_string(lo) +
                                " and " + std::to_string(hi) + ", got " + s);
    return static_cast<unsigned>(v);
}

static std::string entries(unsigned bits) {
    return std::to_string(bits) + " (" + std::to_string(1u << bits) + " entries)";
}

int main(int argc, char* argv[]) {
    if (argc < 2) { usage(argv[0]); return 1; }

    const std::string type = argv[1];
    const std::vector<std::string> args(argv + 2, argv + argc);

    std::unique_ptr<Branchpredictor> predictor;
    std::string config, tracefile;

    // ---- build the predictor from the command line ----
    try {
        if (type == "bimodal") {
            if (args.size() != 2) { usage(argv[0]); return 1; }
            unsigned m = parseBits(args[0], "m", 1, 28);
            predictor = std::make_unique<Bimodal>(m);
            config = "bimodal  m=" + entries(m);
            tracefile = args[1];
        } else if (type == "gshare") {
            if (args.size() != 3) { usage(argv[0]); return 1; }
            unsigned m = parseBits(args[0], "m", 1, 28);
            unsigned h = parseBits(args[1], "h", 0, m);
            predictor = std::make_unique<Gshare>(m, h);
            config = "gshare  m=" + entries(m) + "  h=" + std::to_string(h);
            tracefile = args[2];
        } else if (type == "hybrid") {
            if (args.size() != 5) { usage(argv[0]); return 1; }
            unsigned k  = parseBits(args[0], "k", 1, 28);
            unsigned m1 = parseBits(args[1], "m_bimodal", 1, 28);
            unsigned m2 = parseBits(args[2], "m_gshare", 1, 28);
            unsigned h  = parseBits(args[3], "h", 0, m2);
            predictor = std::make_unique<Hybrid>(k, m1, m2, h);
            config = "hybrid  k=" + entries(k) + "  bimodal m=" + entries(m1) +
                     "  gshare m=" + entries(m2) + " h=" + std::to_string(h);
            tracefile = args[4];
        } else {
            std::cerr << "error: unknown predictor '" << type << "'\n";
            usage(argv[0]);
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        usage(argv[0]);
        return 1;
    }

    // ---- open the trace ----
    std::ifstream trace(tracefile);
    if (!trace) {
        std::cerr << "error: cannot open " << tracefile << "\n";
        return 1;
    }

    // ---- simulate ----
    std::string line;
    uint64_t lineNo = 0, badLines = 0;
    uint64_t num_predictions = 0, mispredictions = 0;
    const uint64_t maxWarnings = 10;

    while (std::getline(trace, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();   // Windows line endings
        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        uint64_t pc;
        char outcome;
        bool ok = static_cast<bool>(iss >> std::hex >> pc >> outcome);

        bool taken = false;
        if (ok) {
            if (outcome == 'T' || outcome == 't')      taken = true;
            else if (outcome == 'N' || outcome == 'n') taken = false;
            else ok = false;                            // reject anything that is not T or N
        }
        if (!ok) {
            if (++badLines <= maxWarnings)
                std::cerr << "warning: bad line " << lineNo << ": " << line << "\n";
            continue;
        }

        bool prediction = predictor->predict(pc);
        ++num_predictions;
        if (prediction != taken) ++mispredictions;
        predictor->update(pc, taken);
    }

    if (trace.bad()) {
        std::cerr << "error: read failure in " << tracefile << "\n";
        return 1;
    }
    if (num_predictions == 0) {
        std::cerr << "error: no valid branches in " << tracefile << "\n";
        return 1;
    }

    // ---- report ----
    double rate = 100.0 * mispredictions / num_predictions;
    std::cout << "config:             " << config << "\n"
              << "trace:              " << tracefile << "\n"
              << "branches:           " << num_predictions << "\n"
              << "mispredictions:     " << mispredictions << "\n"
              << "misprediction rate: " << std::fixed << std::setprecision(2) << rate << "%\n";
    if (badLines > 0)
        std::cout << "skipped lines:      " << badLines << "\n";

    return 0;
}