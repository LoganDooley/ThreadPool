#pragma once

#include <iostream>
#include <mutex>
#include <thread>
#include <vector>
#include <queue>
#include <functional>
#include <future>
#include <exception>

namespace ThreadPool{
    class Pool;

    class ThreadWorker{
        public:
        explicit ThreadWorker(Pool* pool);

        void operator()();
        
        private:
            Pool* m_pool;
    };

    class Pool{
        public:
        explicit Pool(size_t threadCount = std::thread::hardware_concurrency());
        ~Pool();

        template <typename F, typename... Args>
        auto AddTask(F&& f, Args&&... args) -> std::future<std::invoke_result_t<F, Args...>>;

        private:
        friend class ThreadWorker;

        mutable std::mutex m_mutex;
        std::condition_variable m_conditionVariable;

        std::vector<std::thread> m_threads;
        unsigned int m_busyThreads = 0;
        bool m_shutdownRequested = false;

        std::queue<std::function<void()>> m_queue;
    };

    inline ThreadWorker::ThreadWorker(Pool* pool) 
        : m_pool(pool)
    {

    }

    inline void ThreadWorker::operator()(){
        std::unique_lock<std::mutex> lock(m_pool->m_mutex);
        while(!m_pool->m_shutdownRequested || (m_pool->m_shutdownRequested && !m_pool->m_queue.empty()))
        {
            m_pool->m_conditionVariable.wait(lock, [this] {
                return this->m_pool->m_shutdownRequested || !this->m_pool->m_queue.empty();
            });

            if(m_pool->m_shutdownRequested && m_pool->m_queue.empty()){
                break;
            }

            if(!m_pool->m_queue.empty()){
                auto func = m_pool->m_queue.front();
                m_pool->m_queue.pop();

                m_pool->m_busyThreads++;
                lock.unlock();
                func();
                lock.lock();
                m_pool->m_busyThreads--;
            }
        }
    }

    inline Pool::Pool(size_t threadCount)
    {
        m_threads.reserve(threadCount);
        for(size_t i = 0; i < threadCount; ++i){
            m_threads.emplace_back(ThreadWorker(this));
        }
    }

    inline Pool::~Pool() 
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_shutdownRequested = true;
        }
        m_conditionVariable.notify_all();

        for(std::thread& thread : m_threads){
            if(thread.joinable()){
                thread.join();
            }
        }
    }

    template <typename F, typename... Args>
    auto Pool::AddTask(F&& f, Args&&... args) -> std::future<std::invoke_result_t<F, Args...>>
    {
        using ReturnType = std::invoke_result_t<F, Args...>;
        auto func = std::bind(std::forward<F>(f), std::forward<Args>(args)...);

        auto taskPointer = std::make_shared<std::packaged_task<ReturnType()>>(func);

        std::future<ReturnType> result = taskPointer->get_future();

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if(m_shutdownRequested){
                throw std::runtime_error("Attempted to add task to a stopped Pool!");
            }
            m_queue.emplace([taskPointer]() { (*taskPointer)(); });
        }

        m_conditionVariable.notify_one();
        return result;
    }
}