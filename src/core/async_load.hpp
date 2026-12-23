#pragma once

#include "core/job_pool.hpp"

#include <atomic>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <utility>

namespace nvj {

template <typename Result>
class AsyncLoad {
public:
    using Work = std::function<Result(const std::atomic<bool>& cancelled)>;

    AsyncLoad() = default;
    AsyncLoad(const AsyncLoad&) = delete;
    AsyncLoad& operator=(const AsyncLoad&) = delete;

    bool start(JobPool& pool, Work work, bool urgent) {
        const std::shared_ptr<Ticket> ticket = std::make_shared<Ticket>();
        const bool posted = pool.tryPost([ticket, work = std::move(work)]() { ticket->run(work); }, urgent);
        if (posted) {
            ticket_ = ticket;
        }
        return posted;
    }

    bool valid() const { return ticket_ != nullptr; }
    bool ready() const { return ticket_ && ticket_->done.load(); }

    Result take() {
        Result result = std::move(ticket_->result);
        ticket_.reset();
        return result;
    }

    void cancel() {
        if (ticket_) {
            ticket_->cancelled.store(true);
        }
    }

    void drop(JobPool& disposer) {
        if (!ticket_) {
            return;
        }
        ticket_->cancelled.store(true);
        disposer.post([ticket = std::move(ticket_)]() mutable { ticket.reset(); });
        ticket_.reset();
    }

private:
    struct Ticket {
        std::atomic<bool> cancelled{false};
        std::atomic<bool> done{false};
        Result result;

        void run(const Work& work) {
            if (cancelled.load()) {
                fail("loading was cancelled");
                done.store(true);
                return;
            }
            try {
                result = work(cancelled);
            } catch (const std::bad_alloc&) {
                fail("there is not enough memory for this file");
            } catch (const std::exception& problem) {
                fail(problem.what());
            }
            done.store(true);
        }

        void fail(const std::string& reason) {
            result = Result{};
            result.ok = false;
            result.error = reason;
        }
    };

    std::shared_ptr<Ticket> ticket_;
};

}
