#ifndef TASKS_H
#define TASKS_H

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace grupi10 {

// Represents the lifecycle status of a task.
// Shared across Task Management (Person 2) and Reports/Statistics (Person 4).
enum class TaskStatus {
    Pending,
    InProgress,
    Completed
};

// Core Task data model for Group 10.
// Integration notes:
// - Person 1 (User Management): assignedUserId maps to User::id (0 = unassigned).
// - Person 3 (Priorities & Deadlines): can associate priority/deadline by Task::id
//   or extend this single shared struct instead of defining a duplicate Task type.
// - Person 4 (Reports & Statistics): can read tasks via TaskManager getters.
struct Task {
    int id = 0;
    std::string title;
    std::string description;
    int assignedUserId = 0;
    TaskStatus status = TaskStatus::Pending;
    std::string createdAt;  // Format: YYYY-MM-DD
};

// Optional callback supplied by Person 1 (User Management) to verify that a
// positive user ID exists before assigning a task to that user.
using UserValidator = std::function<bool(int)>;

// Default file path matching the repository structure in README.md.
constexpr const char* DEFAULT_TASKS_FILE = "data/tasks.txt";

// Status conversion and validation helpers.
std::string statusToString(TaskStatus status);
bool stringToStatus(const std::string& text, TaskStatus& outStatus);
bool isValidStatus(TaskStatus status);

// General utility helper.
std::string getCurrentDate();

// Manages creation, display, search, update, deletion, status changes,
// and persistence of tasks for the Group 10 Task Management System.
class TaskManager {
public:
    TaskManager() = default;

    int generateNextId() const;
    bool taskExists(int taskId) const;
    std::size_t getTaskCount() const;
    const std::vector<Task>& getAllTasks() const;

private:
    std::vector<Task> tasks_;
    int nextId_ = 1;
};

}  // namespace grupi10

#endif  // TASKS_H
