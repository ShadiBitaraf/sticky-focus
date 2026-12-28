#include "task_store.h"
#include "focus_timer.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;
namespace {
template<class Work>
void measure(const std::string& label, int size, std::ostream* raw, Work work) {
    std::vector<double> times;
    std::uint64_t checksum = 0;
    for(int sample=0;sample<33;++sample) {
        auto start=Clock::now(); checksum+=work();
        const auto us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        if(sample>=3) {
            times.push_back(us); // three warm-up samples, 30 recorded
            if (raw) *raw << label << ',' << size << ',' << sample-3 << ',' << std::setprecision(12) << us << '\n';
        }
    }
    std::sort(times.begin(),times.end());
    std::cout<<label<<','<<size<<",30,"<<(times[14]+times[15])/2<<','<<times.front()<<','<<times.back()<<','<<checksum<<'\n';
}
}
int main(int argc, char** argv) {
    std::ofstream rawFile;
    if (argc > 1) {
        rawFile.open(argv[1]);
        if (!rawFile) throw std::runtime_error("Cannot create raw-sample CSV");
        rawFile << "workload,size,sample_index,elapsed_us\n";
    }
    auto* raw = argc > 1 ? &rawFile : nullptr;
    std::cout<<"workload,size,samples,median_us,min_us,max_us,checksum\n";
    for (const int n : {10,100,1000}) {
        sticky::TaskStore store; std::string error; sticky::TaskId id=0;
        for(int i=0;i<n;++i) if(!store.add("Synthetic task "+std::to_string(i),10,0,false,id,error)) throw std::runtime_error(error);
        measure("lookup_10000",n,raw,[&] {
            std::uint64_t sum=0;
            for(int i=0;i<10000;++i) { const auto* t=store.find(1+static_cast<sticky::TaskId>((i*37)%n)); if(!t) throw std::runtime_error("lookup"); sum+=t->id; }
            return sum;
        });
        measure("validated_restore",n,raw,[&] {
            sticky::TaskStore copy;
            if(!copy.restore(store.all(),error,store.nextId())) throw std::runtime_error(error);
            return copy.all().size();
        });
    }
    measure("elapsed_updates",100000,raw,[] {
        sticky::FocusTimer timer; if(!timer.configure(100000) || !timer.start(0)) throw std::runtime_error("timer setup");
        std::uint64_t completions=0;
        for(int i=1;i<=100000;++i) if(timer.update(i)) ++completions;
        if(completions!=1 || timer.remainingMs()!=0) throw std::runtime_error("timer result");
        return completions;
    });
}
