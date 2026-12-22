// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/stubs/OsalStubs.cpp
// \brief in-memory OSAL fake with failure injection for the Os implementation unit tests
// ======================================================================
#include "OsalStubs.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>

namespace {

struct Injection {
    int32 status;
    unsigned int count;
    unsigned int skip;
};

struct Node {
    bool directory;
    std::string content;
};

struct OpenFile {
    std::string path;
    size_t position;
    int32 access;
};

struct OpenDir {
    std::string path;
    std::vector<std::string> entries;
    size_t next;
};

struct CondVar {
    std::timed_mutex lock;
    std::condition_variable_any condition;
};

struct CountSem {
    std::mutex lock;
    std::condition_variable condition;
    uint32 count;
};

struct Fake {
    std::mutex guard;  // protects everything below except the objects' own locks
    std::vector<Injection> injections[OsalStub::NUM_CALLS];
    unsigned int callCounts[OsalStub::NUM_CALLS];
    bool initialized;
    unsigned int limits[OsalStub::NUM_OBJECT_TYPES];
    std::vector<std::string> createdNames[OsalStub::NUM_OBJECT_TYPES];
    std::set<std::string> liveNames[OsalStub::NUM_OBJECT_TYPES];
    std::map<uint32, std::string> idNames[OsalStub::NUM_OBJECT_TYPES];
    uint32 nextId;
    uint32 lastFileSerial;
    uint32 lastUnlinked;
    size_t maxTransfer;
    size_t capacity;
    std::map<std::string, Node> nodes;
    std::map<uint32, OpenFile> files;
    std::map<uint32, OpenDir> dirs;
    std::map<uint32, std::shared_ptr<std::recursive_timed_mutex>> mutexes;
    std::map<uint32, std::shared_ptr<CondVar>> condvars;
    std::map<uint32, std::shared_ptr<CountSem>> countsems;
    std::vector<uint32> countsemOrder;
    OsalStub::OpenCreateCall lastOpenCreate;
    OsalStub::FileAllocateCall lastFileAllocate;
    size_t blockSize;
    size_t totalBlocks;
    size_t freeBlocks;
    int64 seconds;
    uint32 nanoseconds;
    uint32 lastTimedWait;
    std::vector<std::string> printed;
    std::atomic<unsigned int> waiters{0};
};

// Longest time a blocking call waits before it fails, so that a defect fails a test instead of hanging it
const std::chrono::seconds BLOCK_LIMIT(10);

// Condition variable locks held by the calling thread
thread_local unsigned int t_condVarLocksHeld = 0;

// Injected lock failures the calling thread has not yet matched with an unlock
thread_local unsigned int t_condVarLocksRefused = 0;

// As OSAL OS_TranslatePath: a path must be under a virtual mount point
bool onVolume(const char* path) {
    const std::string text(path);
    const size_t slash = text.find('/', 1);
    const std::string volume = (slash == std::string::npos) ? text : text.substr(0, slash);
    return volume == "/cf" || volume == "/ram";
}

Fake& fake() {
    static Fake s_fake;
    return s_fake;
}

// Count the call and return true with the injected status when one applies
bool intercept(OsalStub::Call call, int32& status) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.callCounts[call]++;
    std::vector<Injection>& list = f.injections[call];
    if (list.empty()) {
        return false;
    }
    Injection& injection = list.front();
    if (injection.skip > 0) {
        injection.skip--;
        return false;
    }
    status = injection.status;
    injection.count--;
    if (injection.count == 0) {
        list.erase(list.begin());
    }
    return true;
}

std::string parentOf(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    return (slash == 0 || slash == std::string::npos) ? std::string("/") : path.substr(0, slash);
}

// Virtual mount point (first path component) of a path
std::string volumeOf(const std::string& path) {
    const size_t slash = path.find('/', 1);
    return (slash == std::string::npos) ? path : path.substr(0, slash);
}

// Path as the host file system resolves it: without trailing slashes
std::string resolved(const char* path) {
    std::string text(path);
    while (text.size() > 1 && text.back() == '/') {
        text.pop_back();
    }
    return text;
}

// Key in Fake::nodes of the content of a file removed while open: as unlink(2), the content lives until the last
// close. The key is no path on a volume, so that no call finds it by name.
const char* const UNLINKED_PREFIX = "unlinked:";

bool isUnlinked(const std::string& key) {
    return key.compare(0, std::strlen(UNLINKED_PREFIX), UNLINKED_PREFIX) == 0;
}

// Whether a path names a directory by its form: a trailing slash, as in `/cf/d/`
bool namesDirectory(const char* path) {
    const size_t length = std::strlen(path);
    return length > 1 && path[length - 1] == '/';
}

// Entries of a directory as readdir reports them. The order is not defined: `.` follows the first entry and `..`
// comes last
std::vector<std::string> entriesOf(const Fake& f, const std::string& path) {
    std::vector<std::string> entries;
    for (const auto& node : f.nodes) {
        if (node.first != path && parentOf(node.first) == path) {
            entries.push_back(node.first.substr(node.first.find_last_of('/') + 1));
            if (entries.size() == 1) {
                entries.push_back(".");
            }
        }
    }
    if (entries.empty()) {
        entries.push_back(".");
    }
    entries.push_back("..");
    return entries;
}

bool hasChildren(const Fake& f, const std::string& path) {
    for (const auto& node : f.nodes) {
        if (node.first != path && parentOf(node.first) == path) {
            return true;
        }
    }
    return false;
}

size_t usedBytes(const Fake& f) {
    size_t used = 0;
    for (const auto& node : f.nodes) {
        used += node.second.content.size();
    }
    return used;
}

// Register a new object; returns OS_SUCCESS and the id, or the OSAL creation failure
int32 createObject(Fake& f, OsalStub::ObjectType type, const char* name, uint32& id) {
    if (!f.initialized) {
        return OS_ERROR;
    }
    if (name != nullptr) {
        if (std::strlen(name) >= OS_MAX_API_NAME) {
            return OS_ERR_NAME_TOO_LONG;
        }
        if (f.liveNames[type].count(name) != 0) {
            return OS_ERR_NAME_TAKEN;
        }
    }
    if (f.idNames[type].size() >= f.limits[type]) {
        return OS_ERR_NO_FREE_IDS;
    }
    if (type == OsalStub::FILE_OBJECT) {
        // As OSAL: the id is the object type and a 16 bit serial; the serial selects the table slot
        std::set<uint32> used;
        for (const auto& live : f.idNames[type]) {
            used.insert((live.first & 0xFFFF) % OS_MAX_NUM_OPEN_FILES);
        }
        if (used.size() >= OS_MAX_NUM_OPEN_FILES) {
            return OS_ERR_NO_FREE_IDS;
        }
        uint32 serial = f.lastFileSerial;
        do {
            serial = (serial + 1) & 0xFFFF;
        } while ((serial == 0) || (used.count(serial % OS_MAX_NUM_OPEN_FILES) != 0));
        f.lastFileSerial = serial;
        id = (static_cast<uint32>(OS_OBJECT_TYPE_OS_STREAM) << 16) | serial;
    } else {
        id = f.nextId++;
    }
    const std::string stored = (name != nullptr) ? name : "";
    f.idNames[type][id] = stored;
    if (name != nullptr) {
        f.liveNames[type].insert(stored);
        f.createdNames[type].push_back(stored);
    }
    return OS_SUCCESS;
}

int32 deleteObject(Fake& f, OsalStub::ObjectType type, uint32 id) {
    const auto found = f.idNames[type].find(id);
    if (found == f.idNames[type].end()) {
        return OS_ERR_INVALID_ID;
    }
    f.liveNames[type].erase(found->second);
    f.idNames[type].erase(found);
    return OS_SUCCESS;
}

}  // namespace

namespace OsalStub {

void reset() {
    t_condVarLocksRefused = 0;
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    for (unsigned int i = 0; i < NUM_CALLS; i++) {
        f.injections[i].clear();
        f.callCounts[i] = 0;
    }
    for (unsigned int i = 0; i < NUM_OBJECT_TYPES; i++) {
        f.limits[i] = 1000;
        if (i == OsalStub::MUTEX_OBJECT) {
            f.limits[i] = OS_MAX_MUTEXES;
        } else if (i == OsalStub::CONDVAR_OBJECT) {
            f.limits[i] = OS_MAX_CONDVARS;
        } else if (i == OsalStub::COUNTSEM_OBJECT) {
            f.limits[i] = OS_MAX_COUNT_SEMAPHORES;
        }
        f.createdNames[i].clear();
        f.liveNames[i].clear();
        f.idNames[i].clear();
    }
    f.initialized = true;
    f.nextId = 0x10001;
    f.lastFileSerial = 0;
    f.lastUnlinked = 0;
    f.maxTransfer = 0;
    f.capacity = static_cast<size_t>(-1);
    f.nodes.clear();
    f.nodes["/cf"] = Node{true, ""};
    f.nodes["/ram"] = Node{true, ""};
    f.files.clear();
    f.dirs.clear();
    f.mutexes.clear();
    f.condvars.clear();
    f.countsems.clear();
    f.countsemOrder.clear();
    f.lastOpenCreate = OpenCreateCall{"", 0, 0};
    f.lastFileAllocate = FileAllocateCall{0, 0};
    f.blockSize = 512;
    f.totalBlocks = 1000;
    f.freeBlocks = 400;
    f.seconds = 0;
    f.nanoseconds = 0;
    f.lastTimedWait = 0;
    f.printed.clear();
    f.waiters = 0;
}

void inject(Call call, int32 status, unsigned int count, unsigned int skip) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.injections[call].push_back(Injection{status, count, skip});
}

unsigned int calls(Call call) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    return f.callCounts[call];
}

void setInitialized(bool initialized) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.initialized = initialized;
}

void setObjectLimit(ObjectType type, unsigned int limit) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.limits[type] = limit;
}

unsigned int liveObjects(ObjectType type) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    return static_cast<unsigned int>(f.idNames[type].size());
}

std::vector<std::string> createdNames(ObjectType type) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    return f.createdNames[type];
}

void reserveName(ObjectType type, const std::string& name) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.liveNames[type].insert(name);
}

void setMaxTransfer(size_t bytes) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.maxTransfer = bytes;
}

void setCapacity(size_t bytes) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.capacity = bytes;
}

void addFile(const std::string& path, const std::string& content) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.nodes[path] = Node{false, content};
}

void addDirectory(const std::string& path) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.nodes[path] = Node{true, ""};
}

bool exists(const std::string& path) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    return f.nodes.count(path) != 0;
}

bool isDirectory(const std::string& path) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto found = f.nodes.find(path);
    return (found != f.nodes.end()) && found->second.directory;
}

std::string fileContent(const std::string& path) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto found = f.nodes.find(path);
    return (found != f.nodes.end()) ? found->second.content : std::string();
}

OpenCreateCall lastOpenCreate() {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    return f.lastOpenCreate;
}

FileAllocateCall lastFileAllocate() {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    return f.lastFileAllocate;
}

void setVolumeStats(size_t blockSize, size_t totalBlocks, size_t freeBlocks) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.blockSize = blockSize;
    f.totalBlocks = totalBlocks;
    f.freeBlocks = freeBlocks;
}

void setMonotonicTime(int64 seconds, uint32 nanoseconds) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.seconds = seconds;
    f.nanoseconds = nanoseconds;
}

uint32 lastTimedWaitMilliseconds() {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    return f.lastTimedWait;
}

uint32 semaphoreCount(unsigned int index) {
    Fake& f = fake();
    std::shared_ptr<CountSem> sem;
    {
        std::lock_guard<std::mutex> lock(f.guard);
        sem = f.countsems.at(f.countsemOrder.at(index));
    }
    std::lock_guard<std::mutex> lock(sem->lock);
    return sem->count;
}

std::vector<std::string> printed() {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    return f.printed;
}

unsigned int condVarWaiters() {
    return fake().waiters.load();
}

unsigned int condVarLocksHeldByCaller() {
    return t_condVarLocksHeld;
}

unsigned int totalCalls() {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    unsigned int total = 0;
    for (unsigned int i = 0; i < OsalStub::NUM_CALLS; i++) {
        total += f.callCounts[i];
    }
    return total;
}

}  // namespace OsalStub

// Node of a path as the host file system resolves it: a path with a trailing slash names a directory only (ENOTDIR
// for a file)
std::map<std::string, Node>::iterator lookup(Fake& f, const char* path) {
    const auto found = f.nodes.find(resolved(path));
    return (found != f.nodes.end() && namesDirectory(path) && !found->second.directory) ? f.nodes.end() : found;
}

// Takes the name from a node, as unlink(2): files that are open on it keep the content until their last close
void unlink(Fake& f, std::map<std::string, Node>::iterator node) {
    std::string unlinked;
    for (auto& file : f.files) {
        if (file.second.path == node->first) {
            if (unlinked.empty()) {
                f.lastUnlinked++;
                unlinked = UNLINKED_PREFIX + std::to_string(f.lastUnlinked);
                f.nodes[unlinked] = node->second;
            }
            file.second.path = unlinked;
        }
    }
    f.nodes.erase(node);
}

using OsalStub::Call;

extern "C" {

// ---------------------------------------------------------------------- files

int32 OS_OpenCreate(osal_id_t* filedes, const char* path, int32 flags, int32 access_mode) {
    int32 status = OS_SUCCESS;
    const bool injected = intercept(Call::OPEN_CREATE, status);
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.lastOpenCreate = OsalStub::OpenCreateCall{path, flags, access_mode};
    if (injected) {
        return status;
    }
    if (std::strlen(path) >= OS_MAX_PATH_LEN) {
        return OS_FS_ERR_PATH_TOO_LONG;
    }
    if (!onVolume(path)) {
        return OS_FS_ERR_PATH_INVALID;
    }
    // As OSAL: the id is allocated before the file is opened or created
    uint32 id = 0;
    status = createObject(f, OsalStub::FILE_OBJECT, nullptr, id);
    if (status != OS_SUCCESS) {
        return status;
    }
    const std::string name = resolved(path);
    auto found = lookup(f, path);
    bool failed = false;
    if (found == f.nodes.end()) {
        // As open(2): a path with a trailing slash names no file, to open or to create
        const auto parent = f.nodes.find(parentOf(name));
        failed = (flags & OS_FILE_FLAG_CREATE) == 0 || namesDirectory(path) || parent == f.nodes.end() ||
                 !parent->second.directory;
        if (!failed) {
            found = f.nodes.insert(std::make_pair(name, Node{false, ""})).first;
        }
    } else if (found->second.directory) {
        // As open(2): a directory opens read-only (reads then fail) and not for writing
        failed = (access_mode != OS_READ_ONLY) || ((flags & (OS_FILE_FLAG_CREATE | OS_FILE_FLAG_TRUNCATE)) != 0);
    }
    if (failed) {
        (void)deleteObject(f, OsalStub::FILE_OBJECT, id);
        return OS_ERROR;
    }
    if ((flags & OS_FILE_FLAG_TRUNCATE) != 0) {
        found->second.content.clear();
    }
    f.files[id] = OpenFile{name, 0, access_mode};
    *filedes = id;
    return OS_SUCCESS;
}

int32 OS_ObjectIdToArrayIndex(osal_objtype_t idtype, osal_id_t object_id, osal_index_t* ArrayIndex) {
    if ((idtype != OS_OBJECT_TYPE_OS_STREAM) || ((object_id >> 16) != idtype)) {
        return OS_ERR_INVALID_ID;
    }
    *ArrayIndex = (object_id & 0xFFFF) % OS_MAX_NUM_OPEN_FILES;
    return OS_SUCCESS;
}

int32 OS_close(osal_id_t filedes) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::CLOSE, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto file = f.files.find(filedes);
    if (file != f.files.end()) {
        const std::string key = file->second.path;
        f.files.erase(file);
        bool open = false;
        for (const auto& other : f.files) {
            open = open || (other.second.path == key);
        }
        if (isUnlinked(key) && !open) {
            f.nodes.erase(key);
        }
    }
    return deleteObject(f, OsalStub::FILE_OBJECT, filedes);
}

int32 OS_read(osal_id_t filedes, void* buffer, size_t nbytes) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::READ, status)) {
        return status;
    }
    // As OSAL OS_CHECK_SIZE
    if ((nbytes == 0) || (nbytes >= (UINT32_MAX / 2))) {
        return OS_ERR_INVALID_SIZE;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto file = f.files.find(filedes);
    if (file == f.files.end()) {
        return OS_ERR_INVALID_ID;
    }
    if (file->second.access == OS_WRITE_ONLY || f.nodes[file->second.path].directory) {
        return OS_ERROR;
    }
    const std::string& content = f.nodes[file->second.path].content;
    size_t available = (file->second.position < content.size()) ? content.size() - file->second.position : 0;
    size_t count = (nbytes < available) ? nbytes : available;
    if (f.maxTransfer != 0 && count > f.maxTransfer) {
        count = f.maxTransfer;
    }
    (void)std::memcpy(buffer, content.data() + file->second.position, count);
    file->second.position += count;
    return static_cast<int32>(count);
}

int32 OS_write(osal_id_t filedes, const void* buffer, size_t nbytes) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::WRITE, status)) {
        return status;
    }
    // As OSAL OS_CHECK_SIZE
    if ((nbytes == 0) || (nbytes >= (UINT32_MAX / 2))) {
        return OS_ERR_INVALID_SIZE;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto file = f.files.find(filedes);
    if (file == f.files.end()) {
        return OS_ERR_INVALID_ID;
    }
    if (file->second.access == OS_READ_ONLY) {
        return OS_ERROR;
    }
    std::string& content = f.nodes[file->second.path].content;
    size_t count = nbytes;
    if (f.maxTransfer != 0 && count > f.maxTransfer) {
        count = f.maxTransfer;
    }
    const size_t used = usedBytes(f);
    const size_t room = (f.capacity > used) ? f.capacity - used : 0;
    const size_t end = file->second.position + count;
    const size_t growth = (end > content.size()) ? end - content.size() : 0;
    if (growth > room) {
        count -= (growth - room);
        // As write(2) on a full device: a short count while room remains, then an error
        if (count == 0) {
            return OS_ERROR;
        }
    }
    if (file->second.position + count > content.size()) {
        content.resize(file->second.position + count, '\0');
    }
    (void)content.replace(file->second.position, count, static_cast<const char*>(buffer), count);
    file->second.position += count;
    return static_cast<int32>(count);
}

int32 OS_lseek(osal_id_t filedes, osal_offset_t offset, uint32 whence) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::LSEEK, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto file = f.files.find(filedes);
    if (file == f.files.end()) {
        return OS_ERR_INVALID_ID;
    }
    long base = 0;
    if (whence == OS_SEEK_CUR) {
        base = static_cast<long>(file->second.position);
    } else if (whence == OS_SEEK_END) {
        // As lseek(2) on Linux: the end of a directory is no offset the POSIX OSAL can return (ext4 reports the
        // largest offset, tmpfs fails with EINVAL)
        if (f.nodes[file->second.path].directory) {
            return OS_ERROR;
        }
        base = static_cast<long>(f.nodes[file->second.path].content.size());
    }
    const long target = base + offset;
    if (target < 0) {
        return OS_ERROR;
    }
    file->second.position = static_cast<size_t>(target);
    return static_cast<int32>(target);
}

int32 OS_FileAllocate(osal_id_t filedes, osal_offset_t offset, osal_offset_t len) {
    int32 status = OS_SUCCESS;
    const bool injected = intercept(Call::FILE_ALLOCATE, status);
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.lastFileAllocate = OsalStub::FileAllocateCall{offset, len};
    if (injected) {
        return status;
    }
    const auto file = f.files.find(filedes);
    if (file == f.files.end()) {
        return OS_ERR_INVALID_ID;
    }
    std::string& content = f.nodes[file->second.path].content;
    const size_t end = static_cast<size_t>(offset + len);
    if (end > content.size()) {
        content.resize(end, '\0');
    }
    return OS_SUCCESS;
}

int32 OS_stat(const char* path, os_fstat_t* filestats) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::STAT, status)) {
        return status;
    }
    if (!onVolume(path)) {
        return OS_FS_ERR_PATH_INVALID;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto found = lookup(f, path);
    if (found == f.nodes.end()) {
        return OS_ERROR;
    }
    (void)std::memset(filestats, 0, sizeof(*filestats));
    filestats->FileModeBits = OS_FILESTAT_MODE_READ | (found->second.directory ? OS_FILESTAT_MODE_DIR : 0);
    filestats->FileSize = found->second.content.size();
    return OS_SUCCESS;
}

// As the POSIX OSAL (remove(3)): removes a file or an empty directory
int32 OS_remove(const char* path) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::REMOVE, status)) {
        return status;
    }
    if (!onVolume(path)) {
        return OS_FS_ERR_PATH_INVALID;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto found = lookup(f, path);
    if (found == f.nodes.end() || (found->second.directory && hasChildren(f, found->first))) {
        return OS_ERROR;
    }
    unlink(f, found);
    return OS_SUCCESS;
}

// Fails with OS_ERROR across volumes, as rename(2) does with EXDEV under the POSIX OSAL
int32 OS_rename(const char* old_filename, const char* new_filename) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::RENAME, status)) {
        return status;
    }
    if (!onVolume(old_filename) || !onVolume(new_filename)) {
        return OS_FS_ERR_PATH_INVALID;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const std::string source = resolved(old_filename);
    const std::string destination = resolved(new_filename);
    const auto found = lookup(f, old_filename);
    const auto parent = f.nodes.find(parentOf(destination));
    if (found == f.nodes.end() || volumeOf(source) != volumeOf(destination) || parent == f.nodes.end() ||
        !parent->second.directory) {
        return OS_ERROR;
    }
    // A file does not take a name with a trailing slash
    if (namesDirectory(new_filename) && !found->second.directory) {
        return OS_ERROR;
    }
    if (source == destination) {
        return OS_SUCCESS;
    }
    // As rename(2): replaces a file by a file and an empty directory by a directory, nothing else; a directory
    // does not move into itself
    const auto replaced = f.nodes.find(destination);
    if (replaced != f.nodes.end() &&
        (replaced->second.directory != found->second.directory || hasChildren(f, destination))) {
        return OS_ERROR;
    }
    if (destination.compare(0, source.size() + 1, source + "/") == 0) {
        return OS_ERROR;
    }
    // Files that are open on a replaced file keep its content
    if (replaced != f.nodes.end()) {
        unlink(f, replaced);
    }
    // The node moves, and with a directory everything below it
    std::map<std::string, Node> moved;
    for (auto node = f.nodes.begin(); node != f.nodes.end();) {
        const bool below = node->first.compare(0, source.size() + 1, source + "/") == 0;
        if (node->first == source || below) {
            moved[destination + node->first.substr(source.size())] = node->second;
            node = f.nodes.erase(node);
        } else {
            ++node;
        }
    }
    for (const auto& node : moved) {
        f.nodes[node.first] = node.second;
    }
    // Open files and directories follow their file or directory
    for (auto& file : f.files) {
        const bool below = file.second.path.compare(0, source.size() + 1, source + "/") == 0;
        if (file.second.path == source || below) {
            file.second.path = destination + file.second.path.substr(source.size());
        }
    }
    for (auto& dir : f.dirs) {
        const bool below = dir.second.path.compare(0, source.size() + 1, source + "/") == 0;
        if (dir.second.path == source || below) {
            dir.second.path = destination + dir.second.path.substr(source.size());
        }
    }
    return OS_SUCCESS;
}

// ---------------------------------------------------------------------- directories

// As the POSIX OSAL: succeeds when the directory already exists
int32 OS_mkdir(const char* path, uint32 access) {
    (void)access;
    int32 status = OS_SUCCESS;
    if (intercept(Call::MKDIR, status)) {
        return status;
    }
    if (!onVolume(path)) {
        return OS_FS_ERR_PATH_INVALID;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const std::string name = resolved(path);
    const auto found = f.nodes.find(name);
    if (found != f.nodes.end()) {
        return found->second.directory ? OS_SUCCESS : OS_ERROR;
    }
    const auto parent = f.nodes.find(parentOf(name));
    if (parent == f.nodes.end() || !parent->second.directory) {
        return OS_ERROR;
    }
    f.nodes[name] = Node{true, ""};
    return OS_SUCCESS;
}

int32 OS_rmdir(const char* path) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::RMDIR, status)) {
        return status;
    }
    if (!onVolume(path)) {
        return OS_FS_ERR_PATH_INVALID;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const std::string name = resolved(path);
    const auto found = lookup(f, path);
    if (found == f.nodes.end() || !found->second.directory || hasChildren(f, name)) {
        return OS_ERROR;
    }
    f.nodes.erase(found);
    return OS_SUCCESS;
}

int32 OS_DirectoryOpen(osal_id_t* dir_id, const char* path) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::DIR_OPEN, status)) {
        return status;
    }
    if (!onVolume(path)) {
        return OS_FS_ERR_PATH_INVALID;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const std::string name = resolved(path);
    const auto found = lookup(f, path);
    if (found == f.nodes.end() || !found->second.directory) {
        return OS_ERROR;
    }
    uint32 id = 0;
    status = createObject(f, OsalStub::DIR_OBJECT, nullptr, id);
    if (status != OS_SUCCESS) {
        return status;
    }
    OpenDir dir;
    dir.path = name;
    dir.next = 0;
    dir.entries = entriesOf(f, name);
    f.dirs[id] = dir;
    *dir_id = id;
    return OS_SUCCESS;
}

int32 OS_DirectoryClose(osal_id_t dir_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::DIR_CLOSE, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.dirs.erase(dir_id);
    return deleteObject(f, OsalStub::DIR_OBJECT, dir_id);
}

int32 OS_DirectoryRewind(osal_id_t dir_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::DIR_REWIND, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto dir = f.dirs.find(dir_id);
    if (dir == f.dirs.end()) {
        return OS_ERR_INVALID_ID;
    }
    // As rewinddir(3): the directory is read anew
    dir->second.entries = entriesOf(f, dir->second.path);
    dir->second.next = 0;
    return OS_SUCCESS;
}

// As the POSIX OSAL: OS_ERROR at the end of the directory
int32 OS_DirectoryRead(osal_id_t dir_id, os_dirent_t* dirent) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::DIR_READ, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto dir = f.dirs.find(dir_id);
    if (dir == f.dirs.end()) {
        return OS_ERR_INVALID_ID;
    }
    if (dir->second.next >= dir->second.entries.size()) {
        return OS_ERROR;
    }
    (void)std::strncpy(dirent->FileName, dir->second.entries[dir->second.next].c_str(), sizeof(dirent->FileName) - 1);
    dirent->FileName[sizeof(dirent->FileName) - 1] = '\0';
    dir->second.next++;
    return OS_SUCCESS;
}

// ---------------------------------------------------------------------- file systems

int32 OS_FileSysStatVolume(const char* name, OS_statvfs_t* statbuf) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::STAT_VOLUME, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const std::string volume = volumeOf(name);
    if (volume != "/cf" && volume != "/ram") {
        return OS_ERR_NAME_NOT_FOUND;
    }
    statbuf->block_size = f.blockSize;
    statbuf->total_blocks = f.totalBlocks;
    statbuf->blocks_free = f.freeBlocks;
    return OS_SUCCESS;
}

int32 OS_FS_GetPhysDriveName(char* PhysDriveName, const char* MountPoint) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::GET_PHYS_DRIVE_NAME, status)) {
        return status;
    }
    const std::string volume = volumeOf(MountPoint);
    if (volume != "/cf" && volume != "/ram") {
        return OS_ERR_NAME_NOT_FOUND;
    }
    (void)std::snprintf(PhysDriveName, OS_FS_PHYS_NAME_LEN, "/host%s", volume.c_str());
    return OS_SUCCESS;
}

// ---------------------------------------------------------------------- mutexes

int32 OS_MutSemCreate(osal_id_t* sem_id, const char* sem_name, uint32 options) {
    (void)options;
    int32 status = OS_SUCCESS;
    if (intercept(Call::MUT_CREATE, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    uint32 id = 0;
    status = createObject(f, OsalStub::MUTEX_OBJECT, sem_name, id);
    if (status == OS_SUCCESS) {
        f.mutexes[id] = std::make_shared<std::recursive_timed_mutex>();
        *sem_id = id;
    }
    return status;
}

static std::shared_ptr<std::recursive_timed_mutex> findMutex(osal_id_t id) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto found = f.mutexes.find(id);
    return (found != f.mutexes.end()) ? found->second : nullptr;
}

int32 OS_MutSemTake(osal_id_t sem_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::MUT_TAKE, status)) {
        return status;
    }
    const std::shared_ptr<std::recursive_timed_mutex> mutex = findMutex(sem_id);
    if (!mutex) {
        return OS_ERR_INVALID_ID;
    }
    return mutex->try_lock_for(BLOCK_LIMIT) ? OS_SUCCESS : OS_SEM_FAILURE;
}

int32 OS_MutSemGive(osal_id_t sem_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::MUT_GIVE, status)) {
        return status;
    }
    const std::shared_ptr<std::recursive_timed_mutex> mutex = findMutex(sem_id);
    if (!mutex) {
        return OS_ERR_INVALID_ID;
    }
    mutex->unlock();
    return OS_SUCCESS;
}

int32 OS_MutSemDelete(osal_id_t sem_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::MUT_DELETE, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.mutexes.erase(sem_id);
    return deleteObject(f, OsalStub::MUTEX_OBJECT, sem_id);
}

// ---------------------------------------------------------------------- condition variables

int32 OS_CondVarCreate(osal_id_t* var_id, const char* var_name, uint32 options) {
    (void)options;
    int32 status = OS_SUCCESS;
    if (intercept(Call::CONDVAR_CREATE, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    uint32 id = 0;
    status = createObject(f, OsalStub::CONDVAR_OBJECT, var_name, id);
    if (status == OS_SUCCESS) {
        f.condvars[id] = std::make_shared<CondVar>();
        *var_id = id;
    }
    return status;
}

static std::shared_ptr<CondVar> findCondVar(osal_id_t id) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto found = f.condvars.find(id);
    return (found != f.condvars.end()) ? found->second : nullptr;
}

int32 OS_CondVarLock(osal_id_t var_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::CONDVAR_LOCK, status)) {
        if (status != OS_SUCCESS) {
            t_condVarLocksRefused++;
        }
        return status;
    }
    const std::shared_ptr<CondVar> var = findCondVar(var_id);
    if (!var) {
        return OS_ERR_INVALID_ID;
    }
    if (!var->lock.try_lock_for(BLOCK_LIMIT)) {
        return OS_ERROR;
    }
    t_condVarLocksHeld++;
    return OS_SUCCESS;
}

// An injected status is returned after the unlock, so a test never leaves the lock held
int32 OS_CondVarUnlock(osal_id_t var_id) {
    int32 status = OS_SUCCESS;
    const bool injected = intercept(Call::CONDVAR_UNLOCK, status);
    const std::shared_ptr<CondVar> var = findCondVar(var_id);
    if (!var) {
        return OS_ERR_INVALID_ID;
    }
    if (t_condVarLocksRefused > 0) {
        // the unlock that follows an injected lock failure, when the test's assert does not stop the caller
        t_condVarLocksRefused--;
        return injected ? status : OS_SUCCESS;
    }
    if (t_condVarLocksHeld == 0) {
        return injected ? status : OS_ERROR;
    }
    t_condVarLocksHeld--;
    var->lock.unlock();
    return injected ? status : OS_SUCCESS;
}

int32 OS_CondVarSignal(osal_id_t var_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::CONDVAR_SIGNAL, status)) {
        return status;
    }
    const std::shared_ptr<CondVar> var = findCondVar(var_id);
    if (!var) {
        return OS_ERR_INVALID_ID;
    }
    var->condition.notify_one();
    return OS_SUCCESS;
}

int32 OS_CondVarBroadcast(osal_id_t var_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::CONDVAR_BROADCAST, status)) {
        return status;
    }
    const std::shared_ptr<CondVar> var = findCondVar(var_id);
    if (!var) {
        return OS_ERR_INVALID_ID;
    }
    var->condition.notify_all();
    return OS_SUCCESS;
}

// The caller holds the condition variable's lock, as OSAL requires
int32 OS_CondVarWait(osal_id_t var_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::CONDVAR_WAIT, status)) {
        return status;
    }
    const std::shared_ptr<CondVar> var = findCondVar(var_id);
    if (!var) {
        return OS_ERR_INVALID_ID;
    }
    std::unique_lock<std::timed_mutex> held(var->lock, std::adopt_lock);
    fake().waiters++;
    const bool notified = var->condition.wait_for(held, BLOCK_LIMIT) == std::cv_status::no_timeout;
    fake().waiters--;
    (void)held.release();
    return notified ? OS_SUCCESS : OS_ERROR;
}

int32 OS_CondVarDelete(osal_id_t var_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::CONDVAR_DELETE, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.condvars.erase(var_id);
    return deleteObject(f, OsalStub::CONDVAR_OBJECT, var_id);
}

// ---------------------------------------------------------------------- counting semaphores

int32 OS_CountSemCreate(osal_id_t* sem_id, const char* sem_name, uint32 sem_initial_value, uint32 options) {
    (void)options;
    int32 status = OS_SUCCESS;
    if (intercept(Call::COUNTSEM_CREATE, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    uint32 id = 0;
    status = createObject(f, OsalStub::COUNTSEM_OBJECT, sem_name, id);
    if (status == OS_SUCCESS) {
        std::shared_ptr<CountSem> sem = std::make_shared<CountSem>();
        sem->count = sem_initial_value;
        f.countsems[id] = sem;
        f.countsemOrder.push_back(id);
        *sem_id = id;
    }
    return status;
}

static std::shared_ptr<CountSem> findCountSem(osal_id_t id) {
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    const auto found = f.countsems.find(id);
    return (found != f.countsems.end()) ? found->second : nullptr;
}

int32 OS_CountSemGive(osal_id_t sem_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::COUNTSEM_GIVE, status)) {
        return status;
    }
    const std::shared_ptr<CountSem> sem = findCountSem(sem_id);
    if (!sem) {
        return OS_ERR_INVALID_ID;
    }
    {
        std::lock_guard<std::mutex> lock(sem->lock);
        sem->count++;
    }
    sem->condition.notify_one();
    return OS_SUCCESS;
}

int32 OS_CountSemTake(osal_id_t sem_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::COUNTSEM_TAKE, status)) {
        return status;
    }
    const std::shared_ptr<CountSem> sem = findCountSem(sem_id);
    if (!sem) {
        return OS_ERR_INVALID_ID;
    }
    std::unique_lock<std::mutex> lock(sem->lock);
    if (!sem->condition.wait_for(lock, BLOCK_LIMIT, [&sem] { return sem->count > 0; })) {
        return OS_SEM_FAILURE;
    }
    sem->count--;
    return OS_SUCCESS;
}

int32 OS_CountSemTimedWait(osal_id_t sem_id, uint32 msecs) {
    int32 status = OS_SUCCESS;
    const bool injected = intercept(Call::COUNTSEM_TIMED_WAIT, status);
    {
        Fake& f = fake();
        std::lock_guard<std::mutex> lock(f.guard);
        f.lastTimedWait = msecs;
    }
    if (injected) {
        return status;
    }
    const std::shared_ptr<CountSem> sem = findCountSem(sem_id);
    if (!sem) {
        return OS_ERR_INVALID_ID;
    }
    std::unique_lock<std::mutex> lock(sem->lock);
    const std::chrono::milliseconds requested(msecs);
    const bool limited = requested > BLOCK_LIMIT;
    if (!sem->condition.wait_for(lock, limited ? BLOCK_LIMIT : requested, [&sem] { return sem->count > 0; })) {
        return limited ? OS_SEM_FAILURE : OS_SEM_TIMEOUT;
    }
    sem->count--;
    return OS_SUCCESS;
}

int32 OS_CountSemDelete(osal_id_t sem_id) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::COUNTSEM_DELETE, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.countsems.erase(sem_id);
    return deleteObject(f, OsalStub::COUNTSEM_OBJECT, sem_id);
}

// ---------------------------------------------------------------------- clock and console

int32 OS_GetMonotonicTime(OS_time_t* time_struct) {
    int32 status = OS_SUCCESS;
    if (intercept(Call::GET_MONOTONIC_TIME, status)) {
        return status;
    }
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    time_struct->ticks = (f.seconds * 10000000) + (f.nanoseconds / 100);
    return OS_SUCCESS;
}

// As OSAL: the formatted message is truncated to OS_BUFFER_SIZE - 1 characters
void OS_printf(const char* string, ...) {
    int32 status = OS_SUCCESS;
    (void)intercept(Call::PRINTF, status);
    char buffer[OS_BUFFER_SIZE];
    va_list arguments;
    va_start(arguments, string);
    (void)vsnprintf(buffer, sizeof(buffer), string, arguments);
    va_end(arguments);
    Fake& f = fake();
    std::lock_guard<std::mutex> lock(f.guard);
    f.printed.push_back(buffer);
}

}  // extern "C"
