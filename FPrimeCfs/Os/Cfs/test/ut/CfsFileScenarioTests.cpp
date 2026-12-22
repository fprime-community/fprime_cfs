// ======================================================================
// \title FPrimeCfs/Os/Cfs/test/ut/CfsFileScenarioTests.cpp
// \brief runs the file services scenario on the OSAL fake
//
// test/osal-file-scenario.txt lists single Os::File, Os::Directory and
// Os::FileSystem calls, each with the status and values it must return. The
// expected results were recorded on the POSIX OSAL of a running cFS system,
// where an integration test of the reference deployment runs the same file.
// Running it here holds the OSAL fake of these unit tests to the behavior of
// the real OSAL.
//
// The unit test build selects the POSIX Os implementations, wrapped in the
// interceptors of F Prime (BUILD_UT). This file alone includes the Os file
// headers as a cFS build does: with the OSAL implementations selected and
// without BUILD_UT. Os::File, Os::Directory and Os::FileSystem are then, in
// this file only, the F Prime common classes on the OSAL implementations,
// which the scenario runs as the reference deployment does. The classes are
// templates, so that the two selections are distinct types in one executable.
// ======================================================================
#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include "CfsOsalTest.hpp"
#include "Fw/Types/String.hpp"

// The Os file headers as in a cFS build, see above. The selection headers share their include guards with
// config/*Selection.hpp, which they replace here.
#pragma push_macro("BUILD_UT")
#undef BUILD_UT
#include "FPrimeCfs/Os/Cfs/selection/DirectorySelection.hpp"
#include "FPrimeCfs/Os/Cfs/selection/FileSelection.hpp"
#include "FPrimeCfs/Os/Cfs/selection/FileSystemSelection.hpp"
#include "Os/Directory.hpp"
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"
#pragma pop_macro("BUILD_UT")

namespace {

using Words = std::vector<std::string>;

// Fails the build should the headers above ever select another implementation
static_assert(std::is_same<Os::File, Os::FileCommon<Os::Cfs::File::CfsFile>>::value, "Os::File is not on OSAL");
static_assert(std::is_same<Os::Directory, Os::DirectoryCommon<Os::Cfs::Directory::CfsDirectory>>::value,
              "Os::Directory is not on OSAL");
static_assert(std::is_same<Os::FileSystem, Os::FileSystemCommon<Os::Cfs::FileSystem::CfsFileSystem>>::value,
              "Os::FileSystem is not on OSAL");

//! A name and the value it stands for
template <typename T>
struct Named {
    const char* name;
    T value;
};

#define NAMED(type, constant) {#constant, type::constant}

const Named<Os::File::Status> FILE_STATUSES[] = {NAMED(Os::File::Status, OP_OK),
                                                 NAMED(Os::File::Status, DOESNT_EXIST),
                                                 NAMED(Os::File::Status, NO_SPACE),
                                                 NAMED(Os::File::Status, NO_PERMISSION),
                                                 NAMED(Os::File::Status, BAD_SIZE),
                                                 NAMED(Os::File::Status, NOT_OPENED),
                                                 NAMED(Os::File::Status, FILE_EXISTS),
                                                 NAMED(Os::File::Status, NOT_SUPPORTED),
                                                 NAMED(Os::File::Status, INVALID_MODE),
                                                 NAMED(Os::File::Status, INVALID_ARGUMENT),
                                                 NAMED(Os::File::Status, NO_MORE_RESOURCES),
                                                 NAMED(Os::File::Status, OTHER_ERROR),
                                                 NAMED(Os::File::Status, OUTSIDE_SANDBOX)};

const Named<Os::File::Mode> FILE_MODES[] = {NAMED(Os::File::Mode, OPEN_CREATE), NAMED(Os::File::Mode, OPEN_READ),
                                            NAMED(Os::File::Mode, OPEN_WRITE), NAMED(Os::File::Mode, OPEN_SYNC_WRITE),
                                            NAMED(Os::File::Mode, OPEN_APPEND)};

const Named<Os::Directory::Status> DIRECTORY_STATUSES[] = {
    NAMED(Os::Directory::Status, OP_OK),          NAMED(Os::Directory::Status, DOESNT_EXIST),
    NAMED(Os::Directory::Status, NO_PERMISSION),  NAMED(Os::Directory::Status, NOT_OPENED),
    NAMED(Os::Directory::Status, NOT_DIR),        NAMED(Os::Directory::Status, NO_MORE_FILES),
    NAMED(Os::Directory::Status, FILE_LIMIT),     NAMED(Os::Directory::Status, BAD_DESCRIPTOR),
    NAMED(Os::Directory::Status, ALREADY_EXISTS), NAMED(Os::Directory::Status, NOT_SUPPORTED),
    NAMED(Os::Directory::Status, OTHER_ERROR)};

const Named<Os::Directory::OpenMode> DIRECTORY_MODES[] = {NAMED(Os::Directory::OpenMode, READ),
                                                          NAMED(Os::Directory::OpenMode, CREATE_IF_MISSING),
                                                          NAMED(Os::Directory::OpenMode, CREATE_EXCLUSIVE)};

const Named<Os::FileSystem::Status> FILE_SYSTEM_STATUSES[] = {NAMED(Os::FileSystem::Status, OP_OK),
                                                              NAMED(Os::FileSystem::Status, ALREADY_EXISTS),
                                                              NAMED(Os::FileSystem::Status, NO_SPACE),
                                                              NAMED(Os::FileSystem::Status, NO_PERMISSION),
                                                              NAMED(Os::FileSystem::Status, NOT_DIR),
                                                              NAMED(Os::FileSystem::Status, IS_DIR),
                                                              NAMED(Os::FileSystem::Status, NOT_EMPTY),
                                                              NAMED(Os::FileSystem::Status, INVALID_PATH),
                                                              NAMED(Os::FileSystem::Status, DOESNT_EXIST),
                                                              NAMED(Os::FileSystem::Status, FILE_LIMIT),
                                                              NAMED(Os::FileSystem::Status, BUSY),
                                                              NAMED(Os::FileSystem::Status, NO_MORE_FILES),
                                                              NAMED(Os::FileSystem::Status, BUFFER_TOO_SMALL),
                                                              NAMED(Os::FileSystem::Status, EXDEV_ERROR),
                                                              NAMED(Os::FileSystem::Status, OVERFLOW_ERROR),
                                                              NAMED(Os::FileSystem::Status, NOT_SUPPORTED),
                                                              NAMED(Os::FileSystem::Status, OTHER_ERROR)};

#undef NAMED

//! Name of a value, as the FPP enumerations of F Prime (Os/Models) name it in the events of the deployment
template <typename T, size_t N>
std::string name(const Named<T> (&table)[N], T value) {
    for (const Named<T>& entry : table) {
        if (entry.value == value) {
            return entry.name;
        }
    }
    return "UNNAMED_" + std::to_string(static_cast<int>(value));
}

//! Value of a name; fails the test when the table does not hold it
template <typename T, size_t N>
T valueOf(const Named<T> (&table)[N], const std::string& text) {
    for (const Named<T>& entry : table) {
        if (text == entry.name) {
            return entry.value;
        }
    }
    ADD_FAILURE() << "Unknown name " << text;
    return table[0].value;
}

std::string name(Os::File::Status status) {
    return name(FILE_STATUSES, status);
}
std::string name(Os::Directory::Status status) {
    return name(DIRECTORY_STATUSES, status);
}
std::string name(Os::FileSystem::Status status) {
    return name(FILE_SYSTEM_STATUSES, status);
}

//! A text as a scenario word; "-" stands for the empty string
std::string word(const std::string& text) {
    return text.empty() ? "-" : text;
}

Words split(const std::string& text) {
    std::istringstream stream(text);
    Words words;
    std::string next;
    while (stream >> next) {
        words.push_back(next);
    }
    return words;
}

std::string join(const Words& words) {
    std::string text;
    for (const std::string& next : words) {
        text += (text.empty() ? "" : " ") + next;
    }
    return text;
}

//! Runs scenario steps as FPrimeApp::OsalProbe of the reference deployment does on command
class CfsFileScenarioTest : public CfsOsalTest {
  protected:
    //! Largest read of a step, and most entries of one directory listing
    enum : unsigned int { MAX_READ_SIZE = 64, MAX_ENTRIES = 16 };

    Words fileSystem(const Words& args) {
        const std::string& operation = args.at(0);
        const char* const path = args.at(1).c_str();
        const char* const path2 = (args.size() > 2) ? args.at(2).c_str() : "";
        Os::FileSystem::Status status = Os::FileSystem::Status::OTHER_ERROR;
        FwSizeType value = 0;
        FwSizeType total = 0;
        Os::FileSystem::PathType path_type = Os::FileSystem::PathType::NOT_EXIST;
        if (operation == "CREATE_DIRECTORY") {
            status = Os::FileSystem::createDirectory(path, false);
        } else if (operation == "CREATE_DIRECTORY_EXCLUSIVE") {
            status = Os::FileSystem::createDirectory(path, true);
        } else if (operation == "REMOVE_DIRECTORY") {
            status = Os::FileSystem::removeDirectory(path);
        } else if (operation == "TOUCH") {
            status = Os::FileSystem::touch(path);
        } else if (operation == "REMOVE_FILE") {
            status = Os::FileSystem::removeFile(path);
        } else if (operation == "RENAME") {
            status = Os::FileSystem::rename(path, path2);
        } else if (operation == "MOVE_FILE") {
            status = Os::FileSystem::moveFile(path, path2);
        } else if (operation == "COPY_FILE") {
            status = Os::FileSystem::copyFile(path, path2);
        } else if (operation == "APPEND_FILE") {
            status = Os::FileSystem::appendFile(path, path2, true);
        } else if (operation == "GET_FILE_SIZE") {
            status = Os::FileSystem::getFileSize(path, value);
        } else if (operation == "GET_PATH_TYPE") {
            status = Os::FileSystem::getSingleton()._getPathType(path, path_type);
            value = static_cast<FwSizeType>(path_type);
        } else if (operation == "GET_FREE_SPACE") {
            status = Os::FileSystem::getFreeSpace(path, total, value);
        } else {
            ADD_FAILURE() << "Unknown file system operation " << operation;
        }
        return {name(status), std::to_string(value)};
    }

    Words position(Words words) {
        FwSizeType position = 0;
        const Os::File::Status status = this->m_file.position(position);
        words.push_back(name(status));
        words.push_back(std::to_string(position));
        return words;
    }

    Words listDirectory() {
        Words names;
        for (unsigned int i = 0; i < MAX_ENTRIES; i++) {
            Fw::String entry;
            const Os::Directory::Status status = this->m_directory.read(entry);
            if (status != Os::Directory::Status::OP_OK) {
                std::sort(names.begin(), names.end());
                names.push_back(name(status));
                return names;
            }
            names.push_back(entry.toChar());
        }
        std::sort(names.begin(), names.end());
        names.push_back("MORE");
        return names;
    }

    //! Run one step and return the words of its result
    Words execute(const Words& step) {
        const std::string& kind = step.at(0);
        const Words args(step.begin() + 1, step.end());
        if (kind == "fs") {
            return this->fileSystem(args);
        }
        if (kind == "open") {
            const bool overwrite = (args.size() > 2) && (args.at(2) == "overwrite");
            return {name(this->m_file.open(
                args.at(0).c_str(), valueOf(FILE_MODES, args.at(1)),
                overwrite ? Os::File::OverwriteType::OVERWRITE : Os::File::OverwriteType::NO_OVERWRITE))};
        }
        if (kind == "close") {
            this->m_file.close();
            return {};
        }
        if (kind == "write") {
            FwSizeType size = args.at(0).size();
            const Os::File::Status status = this->m_file.write(reinterpret_cast<const U8*>(args.at(0).data()), size);
            return {name(status), std::to_string(size)};
        }
        if (kind == "read") {
            U8 buffer[MAX_READ_SIZE];
            FwSizeType size = static_cast<FwSizeType>(std::stoul(args.at(0)));
            EXPECT_LE(size, static_cast<FwSizeType>(MAX_READ_SIZE));
            const Os::File::Status status = this->m_file.read(buffer, size);
            const std::string data(reinterpret_cast<const char*>(buffer),
                                   (status == Os::File::Status::OP_OK) ? size : 0);
            return {name(status), std::to_string(size), word(data)};
        }
        if (kind == "seek") {
            const Os::File::Status status =
                this->m_file.seek(static_cast<FwSignedSizeType>(std::stol(args.at(0))),
                                  (args.at(1) == "abs") ? Os::File::SeekType::ABSOLUTE : Os::File::SeekType::RELATIVE);
            return this->position({name(status)});
        }
        if (kind == "size") {
            FwSizeType size = 0;
            const Os::File::Status status = this->m_file.size(size);
            return this->position({name(status), std::to_string(size)});
        }
        if (kind == "diropen") {
            return {name(this->m_directory.open(args.at(0).c_str(), valueOf(DIRECTORY_MODES, args.at(1))))};
        }
        if (kind == "dirread") {
            Fw::String entry;
            const Os::Directory::Status status = this->m_directory.read(entry);
            return {name(status), word((status == Os::Directory::Status::OP_OK) ? entry.toChar() : "")};
        }
        if (kind == "dirlist") {
            return this->listDirectory();
        }
        if (kind == "dirrewind") {
            return {name(this->m_directory.rewind())};
        }
        if (kind == "dirclose") {
            this->m_directory.close();
            return {};
        }
        if (kind == "end") {
            return {};
        }
        ADD_FAILURE() << "Unknown scenario step " << kind;
        return {};
    }

    Os::File m_file;
    Os::Directory m_directory;
};

//! Whether result words are the expected ones; "*" matches any word
bool matches(const Words& actual, const Words& expected) {
    if (actual.size() != expected.size()) {
        return false;
    }
    for (size_t i = 0; i < actual.size(); i++) {
        if ((expected[i] != "*") && (expected[i] != actual[i])) {
            return false;
        }
    }
    return true;
}

// REQ-OSCFS-001 to 017, 040 to 044: every call of the scenario returns on the fake what it returned on the POSIX OSAL
TEST_F(CfsFileScenarioTest, FakeAgreesWithRealOsal) {
    std::ifstream scenario(OSAL_FILE_SCENARIO);
    ASSERT_TRUE(scenario.is_open()) << "Cannot open " << OSAL_FILE_SCENARIO;
    std::string line;
    unsigned int number = 0;
    unsigned int steps = 0;
    std::string last;
    while (std::getline(scenario, line)) {
        number++;
        line = line.substr(0, line.find('#'));
        const size_t arrow = line.find("->");
        const Words step = split(line.substr(0, arrow));
        if (step.empty()) {
            continue;
        }
        const Words expected = split((arrow == std::string::npos) ? "" : line.substr(arrow + 2));
        const Words actual = this->execute(step);
        EXPECT_TRUE(matches(actual, expected))
            << "line " << number << ": " << join(step) << " -> " << join(actual) << ", expected " << join(expected);
        steps++;
        last = step.at(0);
    }
    EXPECT_GT(steps, 0u);
    // A scenario cut short lacks its last step
    EXPECT_EQ(last, "end");
    // The scenario closes what it opens, and no step asserted
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::FILE_OBJECT), 0u);
    EXPECT_EQ(OsalStub::liveObjects(OsalStub::DIR_OBJECT), 0u);
    EXPECT_EQ(this->m_hook.m_asserts, 0u);
}

}  // namespace
