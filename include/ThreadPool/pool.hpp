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

        void operator()(std::stop_token stopToken);
        
        private:
            Pool* m_pool;
    };

    class Pool{
        public:
        explicit Pool(size_t threadCount = std::thread::hardware_concurrency());
        ~Pool();

        template <typename F, typename... Args>
        requires std::invocable<F, Args...>
        auto AddTask(F&& f, Args&&... args) -> std::future<std::invoke_result_t<F, Args...>>;

        private:
        friend class ThreadWorker;

        mutable std::mutex m_mutex;
        std::condition_variable m_conditionVariable;

        std::vector<std::jthread> m_threads;
        std::atomic<bool> m_acceptingTasks{true}; 

        std::queue<std::move_only_function<void()>> m_queue;
    };

    inline ThreadWorker::ThreadWorker(Pool* pool) 
        : m_pool(pool)
    {

    }

    inline void ThreadWorker::operator()(std::stop_token stopToken){
        std::unique_lock<std::mutex> lock(m_pool->m_mutex);
        
        while(true){
            m_pool->m_conditionVariable.wait(lock, [this, &stopToken] {
                return stopToken.stop_requested() || !this->m_pool->m_queue.empty();
            });

            if(stopToken.stop_requested() && m_pool->m_queue.empty()){
                break;
            }

            if(!m_pool->m_queue.empty()){
                auto func = std::move(m_pool->m_queue.front());
                m_pool->m_queue.pop();

                lock.unlock();
                func();
                lock.lock();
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
        m_acceptingTasks.store(false);
        for(auto& thread : m_threads){
            thread.request_stop();
        }
        m_conditionVariable.notify_all();
    }

    template <typename F, typename... Args>
    requires std::invocable<F, Args...>
    auto Pool::AddTask(F&& f, Args&&... args) -> std::future<std::invoke_result_t<F, Args...>>
    {
        using ReturnType = std::invoke_result_t<F, Args...>;
        
        if(!m_acceptingTasks.load()){
            throw std::runtime_error("Attempted to add a task to a stopped Pool!");
        }
        
        std::packaged_task<ReturnType()> task(
            [f = std::forward<F>(f), ...args = std::forward<Args>(args)]() mutable{
                return std::invoke(std::move(f), std::move(args)...);
            }
        );
        
        std::future<ReturnType> result = task.get_future();

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_queue.emplace([task = std::move(task)]() mutable { 
                task(); 
            });
        }

        m_conditionVariable.notify_one();
        return result;
    }
}