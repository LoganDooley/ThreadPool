#include <iostream>
#include <chrono>
#include <string>
#include "ThreadPool/pool.hpp"

void printHello(int threadNumber){
    std::cout<<"[Task "<<threadNumber<<"] Hello!\n";
}

int longCalculation(int a, int b){
    std::this_thread::sleep_for(std::chrono::milliseconds(2500));
    return a * b;
}

int main(){
    std::cout<<"Initializing Thread Pool\n";

    ThreadPool::Pool pool;

    std::cout<<"Spawning pool tasks\n\n";

    std::vector<std::future<int>> multiplications;
    for(int i = 0; i < 30; i++){
        multiplications.emplace_back(pool.AddTask(longCalculation, i * 2, i));
    }

    std::cout<<"Getting results...\n";

    for(int i = 0; i < 30; i++){
        std::cout<<"Multiply "<<i<<": "<<multiplications[i].get()<<"\n";
    }

    return 0;
}