// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/CfsSyncTests.cpp
// \brief unit tests for the OSAL implementations of Os::Mutex, Os::ConditionVariable
//        and Os::CountingSemaphore
// ======================================================================
#include <atomic>
#include <chrono>
#include <functional>
#include <set>
#include <string>
#include <thread>

#include "CfsOsalTest.hpp"
#include "FPrimeCfs/Os/Cfs/ConditionVariable.hpp"
#include "FPrimeCfs/Os/Cfs/CountingSemaphore.hpp"
#include "FPrimeCfs/Os/Cfs/Mutex.hpp"
#include "Os/Mutex.hpp"
#include "Os/test/ut/interceptors/MutexTestInterceptor.hpp"

using Os::Cfs::CountingSemaphore::CfsCountingSemaphore;
using Os::Cfs::Mutex::CfsConditionVariable;
using Os::Cfs::Mutex::CfsMutex;

namespace {

using MutexStatus = Os::MutexInterface::Status;
using CondStatus = Os::ConditionVariableInterface::Status;
using SemStatus = Os::CountingSemaphoreInterface::Status;

//! Fails the chosen Os::Mutex calls made by the code under test
class FailingMutex : public Os::Test::MutexTestInterceptor {
  public:
    Status take(Os::MutexInterface& real) override {
        const Status status = real.take();
        return this->m_failTake ? Status::ERROR_OTHER : status;
    }
    Status release(Os::MutexInterface& real) override {
        return this->m_failRelease ? Status::ERROR_OTHER : real.release();
    }
    bool m_failTake = false;
    bool m_failRelease = false;
};

//! Runs test code at the two points of pend where the lock order matters
class PendObserver : public Os::Test::MutexTestInterceptor {
  public:
    Status take(Os::MutexInterface& real) override {
        if (std::this_thread::get_id() == this->m_thread) {
            this->m_locksHeldAtTake = OsalStub::condVarLocksHeldByCaller();
        }
        return real.take();
    }
    Status release(Os::MutexInterface& real) override {
        const Status status = real.release();
        if ((std::this_thread::get_id() == this->m_thread) && this->m_afterRelease) {
            // moved out first so the function runs once
            const std::function<void()> run = std::move(this->m_afterRelease);
            this->m_afterRelease = nullptr;
            run();
        }
        return status;
    }
    std::thread::id m_thread;
    std::function<void()> m_afterRelease;
    unsigned int m_locksHeldAtTake = 99;
};

//! Wait, bounded, until the fake reports the wanted number of condition variable waiters
bool waitForWaiters(unsigned int count) {
    for (unsigned int i = 0; (i < 5000) && (OsalStub::condVarWaiters() != count); i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return OsalStub::condVarWaiters() == count;
}

using CfsMutexTest = CfsOsalTest;
using CfsConditionVariableTest = CfsOsalTest;
using CfsCountingSemaphoreTest = CfsOsalTest;

// ----------------------------------------------------------------------
// Mutex
// ----------------------------------------------------------------------

// REQ-OSCFS-019, 031: construction creates one OSAL mutex, destruction deletes it
TEST_F(CfsMutexTest, CreateDelete) {
    {
        CfsMutex mutex;
        EXPECT_EQ(OsalStub::liveObjects(OsalStub::MUTEX_OBJECT), 1u);
        EXPECT_EQ(OsalStub::calls(OsalStub::MUT_CREATE), 1u);
        EXPECT_NE(mutex.getHandle(), nullptr);
    }
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::MUTEX_OBJECT), 0u);
    EXPECT_EQ(OsalStub::calls(OsalStub::MUT_DELETE), 1u);
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// REQ-OSCFS-019, 023, 028: every OSAL object gets a distinct name that fits OS_MAX_API_NAME
TEST_F(CfsMutexTest, UniqueNames) {
    {
        CfsMutex mutexes[8];
        CfsConditionVariable variables[4];
        CfsCountingSemaphore semaphore(0);
    }
    std::set<std::string> names;
    unsigned int total = 0;
    for (const OsalStub::ObjectType type :
         {OsalStub::MUTEX_OBJECT, OsalStub::CONDVAR_OBJECT, OsalStub::COUNTSEM_OBJECT}) {
        for (const std::string& name : OsalStub::createdNames(type)) {
            EXPECT_LT(name.size(), static_cast<size_t>(OS_MAX_API_NAME)) << name;
            EXPECT_FALSE(name.empty());
            names.insert(name);
            total++;
        }
    }
    EXPECT_EQ(total, 13u);
    EXPECT_EQ(names.size(), 13u);
}

// REQ-OSCFS-019, 061: a name already taken in OSAL is retried with a new name
TEST_F(CfsMutexTest, NameTakenRetries) {
    // every other entry of the OSAL table may hold a name this library would generate
    OsalStub::inject(OsalStub::MUT_CREATE, OS_ERR_NAME_TAKEN, OS_MAX_MUTEXES);
    {
        CfsMutex mutex;
        EXPECT_EQ(OsalStub::calls(OsalStub::MUT_CREATE), OS_MAX_MUTEXES + 1u);
        EXPECT_EQ(mutex.take(), MutexStatus::OP_OK);
        EXPECT_EQ(mutex.release(), MutexStatus::OP_OK);
    }
    EXPECT_EQ(m_hook.m_asserts, 0u);
    // the attempts are bounded
    OsalStub::inject(OsalStub::MUT_CREATE, OS_ERR_NAME_TAKEN, OS_MAX_MUTEXES + 1);
    {
        CfsMutex mutex;
    }
    EXPECT_EQ(OsalStub::calls(OsalStub::MUT_CREATE), 2u * (OS_MAX_MUTEXES + 1u));
    EXPECT_EQ(m_hook.m_asserts, 1u);
    EXPECT_EQ(m_hook.m_lastArg, static_cast<FwAssertArgType>(OS_ERR_NAME_TAKEN));
}

// REQ-OSCFS-021: construction asserts when OSAL cannot create the mutex
TEST_F(CfsMutexTest, CreateFailsAsserts) {
    OsalStub::setObjectLimit(OsalStub::MUTEX_OBJECT, 1);
    {
        CfsMutex first;
        EXPECT_EQ(m_hook.m_asserts, 0u);
        CfsMutex second;
        EXPECT_EQ(m_hook.m_asserts, 1u);
        EXPECT_EQ(m_hook.m_lastArg, static_cast<FwAssertArgType>(OS_ERR_NO_FREE_IDS));
    }
    // before OSAL is initialized
    OsalStub::setInitialized(false);
    {
        CfsMutex mutex;
    }
    EXPECT_EQ(m_hook.m_asserts, 2u);
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::MUTEX_OBJECT), 0u);
}

// REQ-OSCFS-020: take locks the OSAL mutex, release unlocks it, and it excludes other tasks
TEST_F(CfsMutexTest, TakeRelease) {
    CfsMutex mutex;
    ASSERT_EQ(mutex.take(), MutexStatus::OP_OK);
    std::atomic<bool> entered{false};
    std::thread other([&]() {
        EXPECT_EQ(mutex.take(), MutexStatus::OP_OK);
        entered = true;
        EXPECT_EQ(mutex.release(), MutexStatus::OP_OK);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(entered);
    ASSERT_EQ(mutex.release(), MutexStatus::OP_OK);
    other.join();
    EXPECT_TRUE(entered);
    EXPECT_EQ(OsalStub::calls(OsalStub::MUT_TAKE), 2u);
    EXPECT_EQ(OsalStub::calls(OsalStub::MUT_GIVE), 2u);
}

// REQ-OSCFS-022: failed OSAL take and give return ERROR_OTHER
TEST_F(CfsMutexTest, TakeReleaseFail) {
    CfsMutex mutex;
    OsalStub::inject(OsalStub::MUT_TAKE, OS_SEM_FAILURE);
    EXPECT_EQ(mutex.take(), MutexStatus::ERROR_OTHER);
    OsalStub::inject(OsalStub::MUT_GIVE, OS_ERR_INVALID_ID);
    EXPECT_EQ(mutex.release(), MutexStatus::ERROR_OTHER);
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// REQ-OSCFS-031: a failed OSAL delete in the destructor does not assert
TEST_F(CfsMutexTest, DeleteFailsQuietly) {
    {
        CfsMutex mutex;
        CfsConditionVariable variable;
        CfsCountingSemaphore semaphore(1);
        OsalStub::inject(OsalStub::MUT_DELETE, OS_ERROR);
        OsalStub::inject(OsalStub::CONDVAR_DELETE, OS_ERROR);
        OsalStub::inject(OsalStub::COUNTSEM_DELETE, OS_ERROR);
    }
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// ----------------------------------------------------------------------
// ConditionVariable
// ----------------------------------------------------------------------

// REQ-OSCFS-023, 027, 031: construction creates one OSAL condition variable, destruction deletes it
TEST_F(CfsConditionVariableTest, CreateDelete) {
    {
        CfsConditionVariable variable;
        EXPECT_EQ(OsalStub::liveObjects(OsalStub::CONDVAR_OBJECT), 1u);
        EXPECT_NE(variable.getHandle(), nullptr);
    }
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::CONDVAR_OBJECT), 0u);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_DELETE), 1u);
    OsalStub::setObjectLimit(OsalStub::CONDVAR_OBJECT, 0);
    {
        CfsConditionVariable variable;
    }
    EXPECT_EQ(m_hook.m_asserts, 1u);
    EXPECT_EQ(m_hook.m_lastArg, static_cast<FwAssertArgType>(OS_ERR_NO_FREE_IDS));
    OsalStub::setObjectLimit(OsalStub::CONDVAR_OBJECT, 4);
    OsalStub::inject(OsalStub::CONDVAR_CREATE, OS_ERR_NAME_TAKEN, OS_MAX_CONDVARS);
    {
        CfsConditionVariable variable;
    }
    EXPECT_EQ(m_hook.m_asserts, 1u);
    OsalStub::inject(OsalStub::CONDVAR_CREATE, OS_ERR_NAME_TAKEN, OS_MAX_CONDVARS + 1);
    {
        CfsConditionVariable variable;
    }
    EXPECT_EQ(m_hook.m_asserts, 2u);
    EXPECT_EQ(m_hook.m_lastArg, static_cast<FwAssertArgType>(OS_ERR_NAME_TAKEN));
}

// REQ-OSCFS-024: pend releases the mutex while waiting and holds it again on return
TEST_F(CfsConditionVariableTest, PendNotify) {
    CfsConditionVariable variable;
    Os::Mutex mutex;
    bool ready = false;
    bool woke = false;
    std::thread waiter([&]() {
        mutex.lock();
        // a failed pend ends the loop, so a defect fails the test instead of retrying for ever
        while (!ready) {
            if (variable.pend(mutex) != CondStatus::OP_OK) {
                ADD_FAILURE() << "pend failed";
                break;
            }
        }
        // the mutex is held here: the main thread cannot be inside its critical section
        woke = true;
        mutex.unLock();
    });
    ASSERT_TRUE(waitForWaiters(1));
    // the waiter released the mutex, or this lock would never return
    mutex.lock();
    EXPECT_FALSE(woke);
    ready = true;
    variable.notify();
    mutex.unLock();
    waiter.join();
    EXPECT_TRUE(woke);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_SIGNAL), 1u);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_LOCK), OsalStub::calls(OsalStub::CONDVAR_UNLOCK));
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// REQ-OSCFS-025: a notifier that runs in the gap between pend's release of the mutex and its wait
// still wakes the pending task
TEST_F(CfsConditionVariableTest, NoLostWakeupInGap) {
    // the notifier calls notify or notifyAll, after releasing the mutex or while holding it
    for (unsigned int variant = 0; variant < 4; variant++) {
        const bool notify_holding_mutex = (variant & 1u) != 0;
        const bool notify_all = (variant & 2u) != 0;
        CfsConditionVariable variable;
        const auto wake = [&]() { notify_all ? variable.notifyAll() : variable.notify(); };
        Os::Mutex mutex;
        PendObserver observer;
        observer.m_thread = std::this_thread::get_id();
        bool ready = false;
        std::atomic<bool> notified{false};
        std::thread notifier;
        observer.m_afterRelease = [&]() {
            notifier = std::thread([&]() {
                mutex.lock();
                ready = true;
                if (notify_holding_mutex) {
                    wake();
                    mutex.unLock();
                } else {
                    mutex.unLock();
                    wake();
                }
                notified = true;
            });
            // Give the notifier time to finish. It cannot while this task holds the condition
            // variable's lock; were that lock not held here, the notify would come before the wait.
            for (unsigned int i = 0; (i < 200) && !notified; i++) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            EXPECT_FALSE(notified) << "notify completed before the pending task was waiting";
        };
        mutex.lock();
        unsigned int pends = 0;
        while (!ready && (pends < 10)) {
            // a lost wake-up shows as the fake's bounded wait failing
            EXPECT_EQ(variable.pend(mutex), CondStatus::OP_OK);
            pends++;
        }
        EXPECT_TRUE(ready);
        mutex.unLock();
        notifier.join();
        EXPECT_TRUE(notified);
    }
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// Section 4.4: pend takes the mutex again only after releasing the condition variable's lock
TEST_F(CfsConditionVariableTest, PendLockOrder) {
    CfsConditionVariable variable;
    Os::Mutex mutex;
    PendObserver observer;
    observer.m_thread = std::this_thread::get_id();
    mutex.lock();
    // the fake's wait returns at once when its status is injected
    OsalStub::inject(OsalStub::CONDVAR_WAIT, OS_SUCCESS);
    EXPECT_EQ(variable.pend(mutex), CondStatus::OP_OK);
    EXPECT_EQ(observer.m_locksHeldAtTake, 0u);
    EXPECT_EQ(OsalStub::condVarLocksHeldByCaller(), 0u);
    mutex.unLock();
}

// REQ-OSCFS-025: notifications at arbitrary points around pend are not lost
TEST_F(CfsConditionVariableTest, NoLostWakeup) {
    CfsConditionVariable variable;
    Os::Mutex mutex;
    for (unsigned int round = 0; round < 200; round++) {
        bool ready = false;
        std::thread waiter([&]() {
            mutex.lock();
            // a failed pend ends the loop, so a defect fails the test instead of retrying for ever
            while (!ready) {
                if (variable.pend(mutex) != CondStatus::OP_OK) {
                    ADD_FAILURE() << "pend failed";
                    break;
                }
            }
            mutex.unLock();
        });
        // no synchronization with the waiter: the notify may come before, during or after pend
        mutex.lock();
        ready = true;
        variable.notify();
        mutex.unLock();
        waiter.join();
    }
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// REQ-OSCFS-026, 047: notify wakes one waiter, notifyAll wakes all of them
TEST_F(CfsConditionVariableTest, NotifyOneAndAll) {
    CfsConditionVariable variable;
    Os::Mutex mutex;
    unsigned int tokens = 0;
    std::atomic<unsigned int> woke{0};
    std::thread waiters[3];
    for (std::thread& waiter : waiters) {
        waiter = std::thread([&]() {
            mutex.lock();
            // a failed pend ends the loop, so a defect fails the test instead of retrying for ever
            while (tokens == 0) {
                if (variable.pend(mutex) != CondStatus::OP_OK) {
                    ADD_FAILURE() << "pend failed";
                    break;
                }
            }
            if (tokens > 0) {
                tokens--;
                woke++;
            }
            mutex.unLock();
        });
    }
    ASSERT_TRUE(waitForWaiters(3));
    mutex.lock();
    tokens = 1;
    variable.notify();
    mutex.unLock();
    ASSERT_TRUE(waitForWaiters(2));
    for (unsigned int i = 0; (i < 5000) && (woke != 1); i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    EXPECT_EQ(woke, 1u);
    mutex.lock();
    tokens = 2;
    variable.notifyAll();
    mutex.unLock();
    for (std::thread& waiter : waiters) {
        waiter.join();
    }
    EXPECT_EQ(woke, 3u);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_SIGNAL), 1u);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_BROADCAST), 1u);
}

// REQ-OSCFS-026: notifying with no waiter is harmless
TEST_F(CfsConditionVariableTest, NotifyWithoutWaiter) {
    CfsConditionVariable variable;
    variable.notify();
    variable.notifyAll();
    EXPECT_EQ(m_hook.m_asserts, 0u);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_LOCK), 2u);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_UNLOCK), 2u);
}

// REQ-OSCFS-048: a failed OSAL lock returns ERROR_OTHER with the mutex still held
TEST_F(CfsConditionVariableTest, PendLockFails) {
    CfsConditionVariable variable;
    Os::Mutex mutex;
    FailingMutex interceptor;
    mutex.lock();
    OsalStub::inject(OsalStub::CONDVAR_LOCK, OS_ERROR);
    EXPECT_EQ(variable.pend(mutex), CondStatus::ERROR_OTHER);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_WAIT), 0u);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_UNLOCK), 0u);
    mutex.unLock();
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// REQ-OSCFS-048: a failed mutex release returns ERROR_OTHER without waiting, internal lock released
TEST_F(CfsConditionVariableTest, PendReleaseFails) {
    CfsConditionVariable variable;
    Os::Mutex mutex;
    FailingMutex interceptor;
    mutex.lock();
    interceptor.m_failRelease = true;
    EXPECT_EQ(variable.pend(mutex), CondStatus::ERROR_OTHER);
    interceptor.m_failRelease = false;
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_WAIT), 0u);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_LOCK), 1u);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_UNLOCK), 1u);
    mutex.unLock();
}

// REQ-OSCFS-048: a failed OSAL wait returns ERROR_OTHER with the mutex taken again
TEST_F(CfsConditionVariableTest, PendWaitFails) {
    CfsConditionVariable variable;
    Os::Mutex mutex;
    PendObserver observer;
    observer.m_thread = std::this_thread::get_id();
    mutex.lock();
    OsalStub::inject(OsalStub::CONDVAR_WAIT, OS_ERROR);
    EXPECT_EQ(variable.pend(mutex), CondStatus::ERROR_OTHER);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_UNLOCK), 1u);
    // the internal lock was released before the mutex was taken again
    EXPECT_EQ(observer.m_locksHeldAtTake, 0u);
    // held again: releasing succeeds and another task can then take it
    mutex.unLock();
    std::thread other([&]() {
        mutex.lock();
        mutex.unLock();
    });
    other.join();
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// REQ-OSCFS-048: a failed OSAL unlock or mutex take after the wait returns ERROR_OTHER
TEST_F(CfsConditionVariableTest, PendUnlockOrTakeFails) {
    Os::Mutex mutex;
    FailingMutex interceptor;
    mutex.lock();
    {
        // the fake's wait returns at once when its status is injected as success
        CfsConditionVariable variable;
        OsalStub::inject(OsalStub::CONDVAR_WAIT, OS_SUCCESS);
        OsalStub::inject(OsalStub::CONDVAR_UNLOCK, OS_ERROR);
        EXPECT_EQ(variable.pend(mutex), CondStatus::ERROR_OTHER);
    }
    CfsConditionVariable variable;
    OsalStub::inject(OsalStub::CONDVAR_WAIT, OS_SUCCESS);
    interceptor.m_failTake = true;
    EXPECT_EQ(variable.pend(mutex), CondStatus::ERROR_OTHER);
    interceptor.m_failTake = false;
    OsalStub::inject(OsalStub::CONDVAR_WAIT, OS_SUCCESS);
    EXPECT_EQ(variable.pend(mutex), CondStatus::OP_OK);
    mutex.unLock();
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

// REQ-OSCFS-049: notify and notifyAll assert when an OSAL call fails
TEST_F(CfsConditionVariableTest, NotifyFailsAsserts) {
    const OsalStub::Call calls[] = {OsalStub::CONDVAR_LOCK, OsalStub::CONDVAR_SIGNAL, OsalStub::CONDVAR_UNLOCK};
    unsigned int expected = 0;
    for (const OsalStub::Call call : calls) {
        CfsConditionVariable variable;
        OsalStub::inject(call, OS_ERR_INVALID_ID);
        variable.notify();
        EXPECT_GT(m_hook.m_asserts, expected) << call;
        expected = m_hook.m_asserts;
        EXPECT_EQ(m_hook.m_lastArg, static_cast<FwAssertArgType>(OS_ERR_INVALID_ID));
    }
    const OsalStub::Call all_calls[] = {OsalStub::CONDVAR_LOCK, OsalStub::CONDVAR_BROADCAST, OsalStub::CONDVAR_UNLOCK};
    for (const OsalStub::Call call : all_calls) {
        CfsConditionVariable variable;
        OsalStub::inject(call, OS_ERR_INVALID_ID);
        variable.notifyAll();
        EXPECT_GT(m_hook.m_asserts, expected) << call;
        expected = m_hook.m_asserts;
    }
    // a failed signal still releases the internal lock
    CfsConditionVariable variable;
    const unsigned int locks = OsalStub::calls(OsalStub::CONDVAR_LOCK);
    const unsigned int unlocks = OsalStub::calls(OsalStub::CONDVAR_UNLOCK);
    OsalStub::inject(OsalStub::CONDVAR_SIGNAL, OS_ERROR);
    variable.notify();
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_LOCK), locks + 1);
    EXPECT_EQ(OsalStub::calls(OsalStub::CONDVAR_UNLOCK), unlocks + 1);
    variable.notify();
}

// ----------------------------------------------------------------------
// CountingSemaphore
// ----------------------------------------------------------------------

// REQ-OSCFS-028, 031, 050: construction creates one OSAL semaphore with the initial count
TEST_F(CfsCountingSemaphoreTest, CreateDelete) {
    {
        CfsCountingSemaphore semaphore(3);
        EXPECT_EQ(OsalStub::liveObjects(OsalStub::COUNTSEM_OBJECT), 1u);
        EXPECT_EQ(OsalStub::semaphoreCount(0), 3u);
        EXPECT_NE(semaphore.getHandle(), nullptr);
    }
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::COUNTSEM_OBJECT), 0u);
    EXPECT_EQ(m_hook.m_asserts, 0u);
    OsalStub::setObjectLimit(OsalStub::COUNTSEM_OBJECT, 0);
    {
        CfsCountingSemaphore semaphore(0);
    }
    EXPECT_EQ(m_hook.m_asserts, 1u);
    EXPECT_EQ(m_hook.m_lastArg, static_cast<FwAssertArgType>(OS_ERR_NO_FREE_IDS));
    OsalStub::setObjectLimit(OsalStub::COUNTSEM_OBJECT, 4);
    OsalStub::inject(OsalStub::COUNTSEM_CREATE, OS_INVALID_SEM_VALUE);
    {
        CfsCountingSemaphore semaphore(0xFFFFFFFFu);
    }
    EXPECT_EQ(m_hook.m_asserts, 2u);
}

// REQ-OSCFS-061: a semaphore name already taken in OSAL is retried with a new name
TEST_F(CfsCountingSemaphoreTest, NameTakenRetries) {
    OsalStub::inject(OsalStub::COUNTSEM_CREATE, OS_ERR_NAME_TAKEN, OS_MAX_COUNT_SEMAPHORES);
    {
        CfsCountingSemaphore semaphore(2);
        EXPECT_EQ(OsalStub::calls(OsalStub::COUNTSEM_CREATE), OS_MAX_COUNT_SEMAPHORES + 1u);
        EXPECT_EQ(OsalStub::semaphoreCount(0), 2u);
    }
    EXPECT_EQ(m_hook.m_asserts, 0u);
    OsalStub::inject(OsalStub::COUNTSEM_CREATE, OS_ERR_NAME_TAKEN, OS_MAX_COUNT_SEMAPHORES + 1);
    {
        CfsCountingSemaphore semaphore(2);
    }
    EXPECT_EQ(m_hook.m_asserts, 1u);
    EXPECT_EQ(m_hook.m_lastArg, static_cast<FwAssertArgType>(OS_ERR_NAME_TAKEN));
}

// REQ-OSCFS-029: post increments and wait decrements the count
TEST_F(CfsCountingSemaphoreTest, PostWait) {
    CfsCountingSemaphore semaphore(1);
    EXPECT_EQ(semaphore.post(), SemStatus::OP_OK);
    EXPECT_EQ(OsalStub::semaphoreCount(0), 2u);
    EXPECT_EQ(semaphore.wait(), SemStatus::OP_OK);
    EXPECT_EQ(semaphore.wait(), SemStatus::OP_OK);
    EXPECT_EQ(OsalStub::semaphoreCount(0), 0u);
    // wait blocks at zero until a post
    std::atomic<bool> done{false};
    std::thread waiter([&]() {
        EXPECT_EQ(semaphore.wait(), SemStatus::OP_OK);
        done = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(done);
    EXPECT_EQ(semaphore.post(), SemStatus::OP_OK);
    waiter.join();
    EXPECT_TRUE(done);
}

// REQ-OSCFS-029, 030: tryWait never blocks and reports ERROR_TIMEOUT at zero
TEST_F(CfsCountingSemaphoreTest, TryWait) {
    CfsCountingSemaphore semaphore(1);
    EXPECT_EQ(semaphore.tryWait(), SemStatus::OP_OK);
    EXPECT_EQ(semaphore.tryWait(), SemStatus::ERROR_TIMEOUT);
    EXPECT_EQ(OsalStub::lastTimedWaitMilliseconds(), 0u);
    EXPECT_EQ(OsalStub::calls(OsalStub::COUNTSEM_TAKE), 0u);
}

// REQ-OSCFS-030, 052: waitTimeout rounds the interval up to whole milliseconds
TEST_F(CfsCountingSemaphoreTest, WaitTimeout) {
    CfsCountingSemaphore semaphore(4);
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(2, 500000)), SemStatus::OP_OK);
    EXPECT_EQ(OsalStub::lastTimedWaitMilliseconds(), 2500u);
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(0, 1)), SemStatus::OP_OK);
    EXPECT_EQ(OsalStub::lastTimedWaitMilliseconds(), 1u);
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(0, 1001)), SemStatus::OP_OK);
    EXPECT_EQ(OsalStub::lastTimedWaitMilliseconds(), 2u);
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(0, 0)), SemStatus::OP_OK);
    EXPECT_EQ(OsalStub::lastTimedWaitMilliseconds(), 0u);
    // the count is zero: the wait expires
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(0, 2000)), SemStatus::ERROR_TIMEOUT);
    EXPECT_EQ(OsalStub::lastTimedWaitMilliseconds(), 2u);
}

// REQ-OSCFS-053: an interval beyond the OSAL millisecond range is ERROR_INVALID, with no OSAL call
TEST_F(CfsCountingSemaphoreTest, WaitTimeoutRange) {
    CfsCountingSemaphore semaphore(2);
    // 4294967 s + 295 ms = 0xFFFFFFFF ms, the largest OSAL timeout
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(4294967, 295000)), SemStatus::OP_OK);
    EXPECT_EQ(OsalStub::lastTimedWaitMilliseconds(), 0xFFFFFFFFu);
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(4294967, 295001)), SemStatus::ERROR_INVALID);
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(0xFFFFFFFFu, 999999)), SemStatus::ERROR_INVALID);
    // 4294968 s is 704 ms when the multiplication wraps at 32 bits
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(4294968, 0)), SemStatus::ERROR_INVALID);
    EXPECT_EQ(OsalStub::calls(OsalStub::COUNTSEM_TIMED_WAIT), 1u);
    EXPECT_EQ(OsalStub::semaphoreCount(0), 1u);
}

// REQ-OSCFS-051: failed OSAL calls return ERROR_OTHER
TEST_F(CfsCountingSemaphoreTest, OsalFailures) {
    CfsCountingSemaphore semaphore(2);
    OsalStub::inject(OsalStub::COUNTSEM_TAKE, OS_SEM_FAILURE);
    EXPECT_EQ(semaphore.wait(), SemStatus::ERROR_OTHER);
    OsalStub::inject(OsalStub::COUNTSEM_GIVE, OS_ERR_INVALID_ID);
    EXPECT_EQ(semaphore.post(), SemStatus::ERROR_OTHER);
    OsalStub::inject(OsalStub::COUNTSEM_TIMED_WAIT, OS_SEM_FAILURE);
    EXPECT_EQ(semaphore.tryWait(), SemStatus::ERROR_OTHER);
    OsalStub::inject(OsalStub::COUNTSEM_TIMED_WAIT, OS_ERROR);
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(1, 0)), SemStatus::ERROR_OTHER);
    OsalStub::inject(OsalStub::COUNTSEM_TIMED_WAIT, OS_SEM_TIMEOUT);
    EXPECT_EQ(semaphore.waitTimeout(Fw::TimeInterval(1, 0)), SemStatus::ERROR_TIMEOUT);
    EXPECT_EQ(OsalStub::semaphoreCount(0), 2u);
    EXPECT_EQ(m_hook.m_asserts, 0u);
}

}  // namespace
