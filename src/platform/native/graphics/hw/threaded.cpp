// Vulkan calls on a thread of their own (the Android app's): the renderer records its lists and goes on while the thread makes the
// calls, and so does the window's code, whose picture the same thread draws and shows after the renderer's work it was handed. The
// lists are copied into a queue; what has no answer is queued, what has one waits for the queue to be done first. One thread
// records everything, so the renderer's command buffer stays open over its lists (one submit a picture: with two threads it was
// submitted at the end of each, under the lock the window's submit took: sdlgpu.cpp)

#include "gpu.h"

#include "graphics/renderwork.h"
#include "heavythread.h"

#include <algorithm>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

namespace Hw
{
namespace
{
constexpr u32 ListsQueued = 4;
constexpr s32 NamesAtOnce = 64;
using Job = std::function<void()>;

class Worker
{
public:
    Worker() : thread_([this] { Run(); })
    {
    }

    ~Worker()
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
        }

        work_.notify_one();
        thread_.join();
    }

    u64 Post(Job job)
    {
        u64 number;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            jobs_.push_back(std::move(job));
            number = ++posted_;
        }

        work_.notify_one();
        return number;
    }

    void WaitFor(u64 number)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        doneChanged_.wait(lock, [this, number] { return done_ >= number; });
    }

    // The thread's own: the backends it plays (the window's first is done with the others' work sent)
    std::vector<Backend*> backends;

private:
    void Run()
    {
        NativeGraphics::CountWorkOnThisThread();
        NativeHeavyThread("Vulkan's");
        for (;;)
        {
            Job job;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                work_.wait(lock, [this] { return !jobs_.empty() || stopping_; });
                if (jobs_.empty())
                {
                    return;
                }

                job = std::move(jobs_.front());
                jobs_.pop_front();
            }

            NativeGraphics::SwitchWork(NativeGraphics::Work::OpenGl);
            job();
            NativeGraphics::SwitchWork(NativeGraphics::Work::None);
            {
                std::lock_guard<std::mutex> lock(mutex_);
                done_++;
            }

            doneChanged_.notify_all();
        }
    }

    std::mutex mutex_;
    std::condition_variable work_;
    std::condition_variable doneChanged_;
    std::deque<Job> jobs_;
    u64 posted_ = 0;
    u64 done_ = 0;
    bool stopping_ = false;
    // (Last: it runs on the members above)
    std::thread thread_;
};

std::shared_ptr<Worker> SharedWorker()
{
    static std::mutex lock;
    static std::weak_ptr<Worker> known;
    std::lock_guard<std::mutex> held(lock);
    std::shared_ptr<Worker> worker = known.lock();
    if (worker == nullptr)
    {
        worker = std::make_shared<Worker>();
        known = worker;
    }

    return worker;
}

class ThreadedBackend final : public Backend
{
public:
    ThreadedBackend(Backend* inner, bool window) : inner_(inner), worker_(SharedWorker()), window_(window)
    {
        Wait([this] {
            worker_->backends.push_back(inner_.get());
            // (Both here now: nothing records anywhere else)
            OneRecordingThread(worker_->backends.size() > 1);
        });
    }

    ~ThreadedBackend() override
    {
        // (Its command buffer is the thread's to submit: nothing left open for the deleting thread)
        Wait([this] {
            for (Backend* backend : worker_->backends)
            {
                backend->Flush();
            }

            std::erase(worker_->backends, inner_.get());
            OneRecordingThread(false);
        });
    }

    const char* Name() const override { return inner_->Name(); }
    std::string Describe() const override { return inner_->Describe(); }
    void MakeCurrent() override {}
    void ParallelCompiles() override {}
    s32 MaxTextureSize() override { return inner_->MaxTextureSize(); }
    s32 MaxAnisotropy() override { return inner_->MaxAnisotropy(); }
    bool SamplesFormat(u32 format) override { return inner_->SamplesFormat(format); }
    size_t ListBytes() const override { return inner_->ListBytes(); }
    bool Ordered() const override { return true; }
    // (The fences are the card's device's: released from any thread)
    void DeleteFence(void* fence) override { inner_->DeleteFence(fence); }

    void Play(const CommandList& list) override
    {
        std::unique_ptr<CommandList> copy;
        {
            // (The window's lists go together when it's shown: it waits there)
            std::unique_lock<std::mutex> lock(mutex_);
            listsChanged_.wait(lock, [this] { return window_ || lists_ < ListsQueued; });
            lists_++;
            if (!spare_.empty())
            {
                copy = std::move(spare_.back());
                spare_.pop_back();
            }
        }

        if (copy == nullptr)
        {
            copy = std::make_unique<CommandList>();
        }

        copy->CopyFrom(list);
        Queue([this, list = copy.release()] {
            inner_->Play(*list);
            {
                std::lock_guard<std::mutex> lock(mutex_);
                spare_.emplace_back(list);
                lists_--;
            }

            listsChanged_.notify_all();
        });
    }

    void NewTextures(s32 count, u32* names) override
    {
        // (Made some at a time: a new area asks for thousands, and each wait for the queue would undo the thread's gain)
        for (s32 i = 0; i < count; i++)
        {
            if (names_.empty())
            {
                names_.resize(NamesAtOnce);
                Wait([this] { inner_->NewTextures(NamesAtOnce, names_.data()); });
            }

            names[i] = names_.back();
            names_.pop_back();
        }
    }

    void NewFramebuffers(s32 count, u32* names) override
    {
        Wait([=, this] { inner_->NewFramebuffers(count, names); });
    }

    u32 StartProgram(const char* vertex, const std::string& fragment, bool dualSource) override
    {
        u32 program = 0;
        Wait([&] { program = inner_->StartProgram(vertex, fragment, dualSource); });
        return program;
    }

    bool FinishProgram(u32 program) override
    {
        bool made = false;
        Wait([&] { made = inner_->FinishProgram(program); });
        return made;
    }

    s32 UniformLocation(u32 program, const char* name) override
    {
        // (Asked again for each copy and decode: the same once the program is made)
        const auto key = std::make_pair(program, std::string(name));
        const auto found = locations_.find(key);
        if (found != locations_.end())
        {
            return found->second;
        }

        s32 location = -1;
        Wait([&] { location = inner_->UniformLocation(program, name); });
        locations_[key] = location;
        return location;
    }

    void Read(u32 framebuffer, s32 x, s32 y, s32 width, s32 height, Format format, s32 rowLength, s32 alignment, void* out) override
    {
        Wait([=, this] { inner_->Read(framebuffer, x, y, width, height, format, rowLength, alignment, out); });
    }

    bool FramebufferComplete(u32 framebuffer) override
    {
        bool complete = false;
        Wait([&] { complete = inner_->FramebufferComplete(framebuffer); });
        return complete;
    }

    bool OutOfMemory() override
    {
        bool out = false;
        Wait([&] { out = inner_->OutOfMemory(); });
        return out;
    }

    // (None: everything is recorded in turn, and the card's queue keeps the order)
    void* Fence() override
    {
        Queue([this] { inner_->Flush(); });
        return nullptr;
    }

    void WaitFence(void* fence) override
    {
        inner_->WaitFence(fence);
    }

    void* NativeTexture(u32 texture) override
    {
        void* native = nullptr;
        Wait([&] { native = inner_->NativeTexture(texture); });
        return native;
    }

    u32 TakeTexture(void* native, s32 width, s32 height) override
    {
        const auto found = taken_.find(native);
        if (found != taken_.end())
        {
            // (The same name again, its size told)
            Queue([=, this] { inner_->TakeTexture(native, width, height); });
            return found->second;
        }

        u32 name = 0;
        Wait([&] { name = inner_->TakeTexture(native, width, height); });
        taken_[native] = name;
        return name;
    }

    void Flush() override
    {
        Queue([this] { inner_->Flush(); });
    }

    u64 SubmitLater() override
    {
        // (At most a picture ahead of the card's work: the one before is sent first)
        worker_->WaitFor(handover_);
        handover_ = worker_->Post([this] { inner_->Flush(); });
        return handover_;
    }

    void WaitSubmitted(u64 number) override
    {
        worker_->WaitFor(number);
    }

    bool WindowFrame(s32 width, s32 height) override
    {
        if (width <= 0 || height <= 0)
        {
            return false;
        }

        Queue([=, this] { inner_->WindowFrame(width, height); });
        return true;
    }

    void ShowWindow() override
    {
        // The picture before shown first (one ahead at most), then this one's work, all of it together: the renderer's sent, so
        // that no command buffer but the window's is open when it's submitted
        Queue([this] { inner_->ShowWindow(); });
        worker_->WaitFor(handover_);
        handover_ = PostQueued();
    }

    void SetVSync(bool on) override
    {
        Queue([=, this] { inner_->SetVSync(on); });
    }

private:
    // The renderer's work goes to the thread at once, the window's is kept until it's shown
    void Queue(Job job)
    {
        if (window_)
        {
            queued_.push_back(std::move(job));
        }
        else
        {
            worker_->Post(std::move(job));
        }
    }

    u64 PostQueued()
    {
        return worker_->Post([this, jobs = std::exchange(queued_, {})] {
            for (Backend* backend : worker_->backends)
            {
                if (backend != inner_.get())
                {
                    backend->Flush();
                }
            }

            for (const Job& job : jobs)
            {
                job();
            }
        });
    }

    void Wait(Job job)
    {
        if (!queued_.empty())
        {
            PostQueued();
        }

        worker_->WaitFor(worker_->Post(std::move(job)));
    }

    std::unique_ptr<Backend> inner_;
    std::shared_ptr<Worker> worker_;
    const bool window_;
    std::mutex mutex_;
    std::condition_variable listsChanged_;
    std::vector<std::unique_ptr<CommandList>> spare_;
    u32 lists_ = 0;
    // The recording thread's alone
    std::vector<Job> queued_;
    u64 handover_ = 0;
    std::vector<u32> names_;
    std::map<std::pair<u32, std::string>, s32> locations_;
    std::map<void*, u32> taken_;
};
}

bool ThreadsVulkan()
{
    // ($TWIN_VULKAN_THREAD=0 or 1; on a phone it's on)
    static const char* asked = std::getenv("TWIN_VULKAN_THREAD");
#ifdef __ANDROID__
    return asked == nullptr || asked[0] != '0';
#else
    return asked != nullptr && asked[0] == '1';
#endif
}

Backend* StartThreadedBackend(Backend* inner, bool window)
{
    return inner != nullptr ? new ThreadedBackend(inner, window) : nullptr;
}
}
