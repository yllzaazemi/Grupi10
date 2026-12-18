#ifndef TASKS_H
#define TASKS_H

#include <cstddef>
#include <functional>
#include <iostream>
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

// General utility and validation helpers.
std::string trimWhitespace(const std::string& text);
std::string getCurrentDate();
bool isValidTaskId(int taskId);
bool isValidTaskTitle(const std::string& title);
bool isValidAssignedUserId(int userId, const UserValidator& userValidator = nullptr,
                           std::string* errorMessage = nullptr);

// Manages creation, display, search, update, deletion, status changes,
// and persistence of tasks for the Group 10 Task Management System.
class TaskManager {
public:
    TaskManager() = default;

    int generateNextId() const;
    bool taskExists(int taskId) const;
    std::size_t getTaskCount() const;
    const std::vector<Task>& getAllTasks() const;

    // Task creation.
    bool createTask(const std::string& title,
                    const std::string& description,
                    int assignedUserId,
                    TaskStatus initialStatus = TaskStatus::Pending,
                    const UserValidator& userValidator = nullptr,
                    std::string* errorMessage = nullptr,
                    int* createdTaskId = nullptr);

    bool addTaskWithId(const Task& task,
                       const UserValidator& userValidator = nullptr,
                       std::string* errorMessage = nullptr);

    // Console display.
    void displayTaskDetails(const Task& task, std::ostream& out = std::cout) const;
    void displayTasks(const std::vector<Task>& taskList,
                      const std::string& heading,
                      std::ostream& out = std::cout) const;
    void displayAllTasks(std::ostream& out = std::cout) const;

    // Task search and filtering (also useful for Reports & Statistics).
    const Task* findTaskById(int taskId) const;
    Task* findTaskById(int taskId);
    std::vector<Task> searchTasksByTitle(const std::string& query) const;
    std::vector<Task> getTasksByUser(int userId) const;
    std::vector<Task> getTasksByStatus(TaskStatus status) const;

    // Task updates (all fields are validated before saving changes).
    bool updateTask(int taskId,
                    const std::string& newTitle,
                    const std::string& newDescription,
                    int newAssignedUserId,
                    TaskStatus newStatus,
                    const UserValidator& userValidator = nullptr,
                    std::string* errorMessage = nullptr);
    bool updateTaskTitle(int taskId,
                         const std::string& newTitle,
                         std::string* errorMessage = nullptr);
    bool updateTaskDescription(int taskId,
                               const std::string& newDescription,
                               std::string* errorMessage = nullptr);
    bool assignTaskToUser(int taskId,
                          int newUserId,
                          const UserValidator& userValidator = nullptr,
                          std::string* errorMessage = nullptr);

    // Status management.
    bool getTaskStatus(int taskId, TaskStatus& outStatus) const;
    bool updateTaskStatus(int taskId,
                          TaskStatus newStatus,
                          std::string* errorMessage = nullptr);
    bool updateTaskStatusFromString(int taskId,
                                    const std::string& statusText,
                                    std::string* errorMessage = nullptr);

    // Task deletion.
    bool deleteTask(int taskId, std::string* errorMessage = nullptr);

    // Persistent text-file storage (format: id|title|description|assignedUserId|status|createdAt).
    bool saveToFile(const std::string& filePath = DEFAULT_TASKS_FILE,
                    std::string* errorMessage = nullptr) const;
    bool loadFromFile(const std::string& filePath = DEFAULT_TASKS_FILE,
                      std::string* errorMessage = nullptr);

private:
    std::vector<Task> tasks_;
    int nextId_ = 1;
};

// Interactive console menu for Task Creation and Management.
// Accepts custom streams for testing and easy integration into main.cpp.
void runTaskManagementMenu(TaskManager& manager,
                           const UserValidator& userValidator = nullptr,
                           const std::string& dataFilePath = DEFAULT_TASKS_FILE,
                           std::istream& in = std::cin,
                           std::ostream& out = std::cout);

}  // namespace grupi10

#endif  // TASKS_H
