#include "tasks.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace grupi10 {

namespace {

std::string toLowerCopy(const std::string& text) {
    std::string lowered = text;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return lowered;
}

void setError(std::string* errorMessage, const std::string& message) {
    if (errorMessage != nullptr) {
        *errorMessage = message;
    }
}

std::string truncateForColumn(const std::string& text, std::size_t maxWidth) {
    if (text.size() <= maxWidth) {
        return text;
    }
    if (maxWidth <= 3) {
        return text.substr(0, maxWidth);
    }
    return text.substr(0, maxWidth - 3) + "...";
}

std::string formatAssignedUser(int userId) {
    if (userId == 0) {
        return "Unassigned";
    }
    return "User #" + std::to_string(userId);
}

}  // namespace

std::string statusToString(TaskStatus status) {
    switch (status) {
        case TaskStatus::Pending:
            return "Pending";
        case TaskStatus::InProgress:
            return "In Progress";
        case TaskStatus::Completed:
            return "Completed";
    }
    return "Unknown";
}

bool stringToStatus(const std::string& text, TaskStatus& outStatus) {
    const std::string normalized = toLowerCopy(text);
    if (normalized == "pending" || normalized == "1") {
        outStatus = TaskStatus::Pending;
        return true;
    }
    if (normalized == "in progress" || normalized == "in_progress" ||
        normalized == "inprogress" || normalized == "2") {
        outStatus = TaskStatus::InProgress;
        return true;
    }
    if (normalized == "completed" || normalized == "done" || normalized == "3") {
        outStatus = TaskStatus::Completed;
        return true;
    }
    return false;
}

bool isValidStatus(TaskStatus status) {
    return status == TaskStatus::Pending ||
           status == TaskStatus::InProgress ||
           status == TaskStatus::Completed;
}

std::string trimWhitespace(const std::string& text) {
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    std::size_t end = text.size();
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(start, end - start);
}

std::string getCurrentDate() {
    const std::time_t now = std::time(nullptr);
    std::tm localTime{};
#if defined(_WIN32)
    localtime_s(&localTime, &now);
#else
    localtime_r(&now, &localTime);
#endif
    std::ostringstream oss;
    oss << std::put_time(&localTime, "%Y-%m-%d");
    return oss.str();
}

bool isValidTaskId(int taskId) {
    return taskId > 0;
}

bool isValidTaskTitle(const std::string& title) {
    return !trimWhitespace(title).empty();
}

bool isValidAssignedUserId(int userId, const UserValidator& userValidator,
                           std::string* errorMessage) {
    if (userId < 0) {
        setError(errorMessage, "Assigned user ID cannot be negative (use 0 for unassigned).");
        return false;
    }
    if (userId > 0 && userValidator && !userValidator(userId)) {
        setError(errorMessage, "Assigned user ID " + std::to_string(userId) + " does not exist.");
        return false;
    }
    return true;
}

int TaskManager::generateNextId() const {
    return nextId_;
}

bool TaskManager::taskExists(int taskId) const {
    return std::any_of(tasks_.begin(), tasks_.end(),
                       [taskId](const Task& task) { return task.id == taskId; });
}

std::size_t TaskManager::getTaskCount() const {
    return tasks_.size();
}

const std::vector<Task>& TaskManager::getAllTasks() const {
    return tasks_;
}

bool TaskManager::createTask(const std::string& title,
                             const std::string& description,
                             int assignedUserId,
                             TaskStatus initialStatus,
                             const UserValidator& userValidator,
                             std::string* errorMessage,
                             int* createdTaskId) {
    const std::string cleanedTitle = trimWhitespace(title);
    const std::string cleanedDescription = trimWhitespace(description);

    if (cleanedTitle.empty()) {
        setError(errorMessage, "Task title cannot be empty.");
        return false;
    }
    if (!isValidStatus(initialStatus)) {
        setError(errorMessage, "Invalid initial task status.");
        return false;
    }
    if (!isValidAssignedUserId(assignedUserId, userValidator, errorMessage)) {
        return false;
    }

    int newId = nextId_;
    while (taskExists(newId)) {
        ++newId;
    }

    Task newTask;
    newTask.id = newId;
    newTask.title = cleanedTitle;
    newTask.description = cleanedDescription;
    newTask.assignedUserId = assignedUserId;
    newTask.status = initialStatus;
    newTask.createdAt = getCurrentDate();

    tasks_.push_back(newTask);
    nextId_ = newId + 1;

    if (createdTaskId != nullptr) {
        *createdTaskId = newTask.id;
    }
    return true;
}

bool TaskManager::addTaskWithId(const Task& task,
                                const UserValidator& userValidator,
                                std::string* errorMessage) {
    if (!isValidTaskId(task.id)) {
        setError(errorMessage, "Task ID must be a positive integer.");
        return false;
    }
    if (taskExists(task.id)) {
        setError(errorMessage, "A task with ID " + std::to_string(task.id) + " already exists.");
        return false;
    }
    const std::string cleanedTitle = trimWhitespace(task.title);
    if (cleanedTitle.empty()) {
        setError(errorMessage, "Task title cannot be empty.");
        return false;
    }
    if (!isValidStatus(task.status)) {
        setError(errorMessage, "Invalid task status.");
        return false;
    }
    if (!isValidAssignedUserId(task.assignedUserId, userValidator, errorMessage)) {
        return false;
    }

    Task sanitized = task;
    sanitized.title = cleanedTitle;
    sanitized.description = trimWhitespace(task.description);
    if (trimWhitespace(sanitized.createdAt).empty()) {
        sanitized.createdAt = getCurrentDate();
    } else {
        sanitized.createdAt = trimWhitespace(sanitized.createdAt);
    }

    tasks_.push_back(sanitized);
    if (sanitized.id >= nextId_) {
        nextId_ = sanitized.id + 1;
    }
    return true;
}

void TaskManager::displayTaskDetails(const Task& task, std::ostream& out) const {
    out << "----------------------------------------\n";
    out << "Task ID      : " << task.id << '\n';
    out << "Title        : " << task.title << '\n';
    out << "Description  : " << (task.description.empty() ? "(none)" : task.description) << '\n';
    out << "Assigned To  : " << formatAssignedUser(task.assignedUserId) << '\n';
    out << "Status       : " << statusToString(task.status) << '\n';
    out << "Created Date : " << (task.createdAt.empty() ? "(unknown)" : task.createdAt) << '\n';
    out << "----------------------------------------\n";
}

void TaskManager::displayTasks(const std::vector<Task>& taskList,
                               const std::string& heading,
                               std::ostream& out) const {
    out << "\n=== " << heading << " ===\n";
    if (taskList.empty()) {
        out << "No tasks to display.\n";
        return;
    }

    out << std::left
        << std::setw(6) << "ID"
        << std::setw(28) << "Title"
        << std::setw(14) << "Assigned"
        << std::setw(14) << "Status"
        << std::setw(12) << "Created" << '\n';
    out << std::string(74, '-') << '\n';

    for (const Task& task : taskList) {
        out << std::left
            << std::setw(6) << task.id
            << std::setw(28) << truncateForColumn(task.title, 26)
            << std::setw(14) << formatAssignedUser(task.assignedUserId)
            << std::setw(14) << statusToString(task.status)
            << std::setw(12) << (task.createdAt.empty() ? "-" : task.createdAt)
            << '\n';
    }
    out << "Total: " << taskList.size() << " task(s).\n";
}

void TaskManager::displayAllTasks(std::ostream& out) const {
    displayTasks(tasks_, "All Tasks", out);
}

const Task* TaskManager::findTaskById(int taskId) const {
    if (!isValidTaskId(taskId)) {
        return nullptr;
    }
    const auto it = std::find_if(tasks_.begin(), tasks_.end(),
                                 [taskId](const Task& task) { return task.id == taskId; });
    return it == tasks_.end() ? nullptr : &(*it);
}

Task* TaskManager::findTaskById(int taskId) {
    if (!isValidTaskId(taskId)) {
        return nullptr;
    }
    const auto it = std::find_if(tasks_.begin(), tasks_.end(),
                                 [taskId](const Task& task) { return task.id == taskId; });
    return it == tasks_.end() ? nullptr : &(*it);
}

std::vector<Task> TaskManager::searchTasksByTitle(const std::string& query) const {
    const std::string cleanedQuery = toLowerCopy(trimWhitespace(query));
    if (cleanedQuery.empty()) {
        return {};
    }

    std::vector<Task> matches;
    for (const Task& task : tasks_) {
        if (toLowerCopy(task.title).find(cleanedQuery) != std::string::npos) {
            matches.push_back(task);
        }
    }
    return matches;
}

std::vector<Task> TaskManager::getTasksByUser(int userId) const {
    std::vector<Task> matches;
    for (const Task& task : tasks_) {
        if (task.assignedUserId == userId) {
            matches.push_back(task);
        }
    }
    return matches;
}

std::vector<Task> TaskManager::getTasksByStatus(TaskStatus status) const {
    std::vector<Task> matches;
    for (const Task& task : tasks_) {
        if (task.status == status) {
            matches.push_back(task);
        }
    }
    return matches;
}

bool TaskManager::updateTask(int taskId,
                             const std::string& newTitle,
                             const std::string& newDescription,
                             int newAssignedUserId,
                             TaskStatus newStatus,
                             const UserValidator& userValidator,
                             std::string* errorMessage) {
    Task* task = findTaskById(taskId);
    if (task == nullptr) {
        setError(errorMessage, "Task with ID " + std::to_string(taskId) + " was not found.");
        return false;
    }

    const std::string cleanedTitle = trimWhitespace(newTitle);
    const std::string cleanedDescription = trimWhitespace(newDescription);

    if (cleanedTitle.empty()) {
        setError(errorMessage, "Updated task title cannot be empty.");
        return false;
    }
    if (!isValidStatus(newStatus)) {
        setError(errorMessage, "Invalid task status.");
        return false;
    }
    if (!isValidAssignedUserId(newAssignedUserId, userValidator, errorMessage)) {
        return false;
    }

    task->title = cleanedTitle;
    task->description = cleanedDescription;
    task->assignedUserId = newAssignedUserId;
    task->status = newStatus;
    return true;
}

bool TaskManager::updateTaskTitle(int taskId,
                                  const std::string& newTitle,
                                  std::string* errorMessage) {
    Task* task = findTaskById(taskId);
    if (task == nullptr) {
        setError(errorMessage, "Task with ID " + std::to_string(taskId) + " was not found.");
        return false;
    }
    const std::string cleanedTitle = trimWhitespace(newTitle);
    if (cleanedTitle.empty()) {
        setError(errorMessage, "Updated task title cannot be empty.");
        return false;
    }
    task->title = cleanedTitle;
    return true;
}

bool TaskManager::updateTaskDescription(int taskId,
                                        const std::string& newDescription,
                                        std::string* errorMessage) {
    Task* task = findTaskById(taskId);
    if (task == nullptr) {
        setError(errorMessage, "Task with ID " + std::to_string(taskId) + " was not found.");
        return false;
    }
    task->description = trimWhitespace(newDescription);
    return true;
}

bool TaskManager::assignTaskToUser(int taskId,
                                   int newUserId,
                                   const UserValidator& userValidator,
                                   std::string* errorMessage) {
    Task* task = findTaskById(taskId);
    if (task == nullptr) {
        setError(errorMessage, "Task with ID " + std::to_string(taskId) + " was not found.");
        return false;
    }
    if (!isValidAssignedUserId(newUserId, userValidator, errorMessage)) {
        return false;
    }
    task->assignedUserId = newUserId;
    return true;
}

bool TaskManager::getTaskStatus(int taskId, TaskStatus& outStatus) const {
    const Task* task = findTaskById(taskId);
    if (task == nullptr) {
        return false;
    }
    outStatus = task->status;
    return true;
}

bool TaskManager::updateTaskStatus(int taskId,
                                   TaskStatus newStatus,
                                   std::string* errorMessage) {
    Task* task = findTaskById(taskId);
    if (task == nullptr) {
        setError(errorMessage, "Task with ID " + std::to_string(taskId) + " was not found.");
        return false;
    }
    if (!isValidStatus(newStatus)) {
        setError(errorMessage, "Invalid task status.");
        return false;
    }
    task->status = newStatus;
    return true;
}

bool TaskManager::updateTaskStatusFromString(int taskId,
                                             const std::string& statusText,
                                             std::string* errorMessage) {
    TaskStatus parsedStatus = TaskStatus::Pending;
    if (!stringToStatus(trimWhitespace(statusText), parsedStatus)) {
        setError(errorMessage,
                 "Invalid status. Use Pending (1), In Progress (2), or Completed (3).");
        return false;
    }
    return updateTaskStatus(taskId, parsedStatus, errorMessage);
}

bool TaskManager::deleteTask(int taskId, std::string* errorMessage) {
    if (!isValidTaskId(taskId)) {
        setError(errorMessage, "Task ID must be a positive integer.");
        return false;
    }
    const auto it = std::find_if(tasks_.begin(), tasks_.end(),
                                 [taskId](const Task& task) { return task.id == taskId; });
    if (it == tasks_.end()) {
        setError(errorMessage, "Task with ID " + std::to_string(taskId) + " was not found.");
        return false;
    }
    tasks_.erase(it);
    return true;
}

}  // namespace grupi10
