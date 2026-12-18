#include "tasks.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_set>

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

bool parseStrictInt(const std::string& raw, int& outValue) {
    const std::string text = trimWhitespace(raw);
    if (text.empty()) {
        return false;
    }

    errno = 0;
    char* endPtr = nullptr;
    const long parsed = std::strtol(text.c_str(), &endPtr, 10);
    if (errno == ERANGE || endPtr != text.c_str() + text.size()) {
        return false;
    }
    if (parsed < std::numeric_limits<int>::min() ||
        parsed > std::numeric_limits<int>::max()) {
        return false;
    }

    outValue = static_cast<int>(parsed);
    return true;
}

bool isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

bool isValidDateString(const std::string& date) {
    if (date.empty()) {
        return true;
    }
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') {
        return false;
    }
    for (std::size_t i = 0; i < date.size(); ++i) {
        if (i == 4 || i == 7) {
            continue;
        }
        if (!std::isdigit(static_cast<unsigned char>(date[i]))) {
            return false;
        }
    }
    int year = 0;
    int month = 0;
    int day = 0;
    if (!parseStrictInt(date.substr(0, 4), year) ||
        !parseStrictInt(date.substr(5, 2), month) ||
        !parseStrictInt(date.substr(8, 2), day)) {
        return false;
    }
    if (year < 1 || month < 1 || month > 12 || day < 1) {
        return false;
    }
    static constexpr int daysInMonth[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int maxDay = daysInMonth[month - 1];
    if (month == 2 && isLeapYear(year)) {
        maxDay = 29;
    }
    return day <= maxDay;
}

std::string escapeField(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (char ch : value) {
        switch (ch) {
            case '\\':
                escaped += "\\\\";
                break;
            case '|':
                escaped += "\\|";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            default:
                escaped += ch;
                break;
        }
    }
    return escaped;
}

bool splitEscapedLine(const std::string& line, std::vector<std::string>& outFields) {
    outFields.clear();
    std::string current;
    bool escaping = false;

    for (char ch : line) {
        if (escaping) {
            switch (ch) {
                case '\\':
                    current += '\\';
                    break;
                case '|':
                    current += '|';
                    break;
                case 'n':
                    current += '\n';
                    break;
                case 'r':
                    current += '\r';
                    break;
                default:
                    return false;
            }
            escaping = false;
        } else if (ch == '\\') {
            escaping = true;
        } else if (ch == '|') {
            outFields.push_back(current);
            current.clear();
        } else {
            current += ch;
        }
    }

    if (escaping) {
        return false;
    }
    outFields.push_back(current);
    return true;
}

bool readLineSafe(std::istream& in, std::string& outLine) {
    return static_cast<bool>(std::getline(in, outLine));
}

bool promptInt(std::istream& in, std::ostream& out, const std::string& prompt, int& outValue) {
    out << prompt;
    std::string line;
    if (!readLineSafe(in, line)) {
        return false;
    }
    if (!parseStrictInt(line, outValue)) {
        out << "Invalid number. Please enter a valid integer.\n";
        return false;
    }
    return true;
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
    const std::string normalized = toLowerCopy(trimWhitespace(text));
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
        if (!isValidDateString(sanitized.createdAt)) {
            setError(errorMessage, "Invalid creation date format. Expected YYYY-MM-DD.");
            return false;
        }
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

bool TaskManager::saveToFile(const std::string& filePath, std::string* errorMessage) const {
    const std::string cleanedPath = trimWhitespace(filePath);
    if (cleanedPath.empty()) {
        setError(errorMessage, "File path cannot be empty.");
        return false;
    }

    const std::filesystem::path targetPath(cleanedPath);
    if (targetPath.has_parent_path()) {
        std::error_code dirError;
        std::filesystem::create_directories(targetPath.parent_path(), dirError);
        if (dirError) {
            setError(errorMessage, "Failed to create data directory: " + dirError.message());
            return false;
        }
    }

    const std::filesystem::path tempPath(cleanedPath + ".tmp");
    std::ofstream outFile(tempPath, std::ios::out | std::ios::trunc);
    if (!outFile.is_open()) {
        setError(errorMessage, "Failed to open temporary file for writing: " + tempPath.string());
        return false;
    }

    outFile << "# id|title|description|assignedUserId|status|createdAt\n";
    for (const Task& task : tasks_) {
        outFile << task.id << '|'
                << escapeField(task.title) << '|'
                << escapeField(task.description) << '|'
                << task.assignedUserId << '|'
                << statusToString(task.status) << '|'
                << escapeField(task.createdAt) << '\n';
    }

    outFile.flush();
    if (!outFile.good()) {
        outFile.close();
        std::error_code removeError;
        std::filesystem::remove(tempPath, removeError);
        setError(errorMessage, "Failed while writing task data to disk.");
        return false;
    }
    outFile.close();

    std::error_code renameError;
    std::filesystem::rename(tempPath, targetPath, renameError);
    if (renameError) {
        std::error_code removeError;
        std::filesystem::remove(tempPath, removeError);
        setError(errorMessage, "Failed to finalize saved task file: " + renameError.message());
        return false;
    }

    return true;
}

bool TaskManager::loadFromFile(const std::string& filePath, std::string* errorMessage) {
    const std::string cleanedPath = trimWhitespace(filePath);
    if (cleanedPath.empty()) {
        setError(errorMessage, "File path cannot be empty.");
        return false;
    }

    if (!std::filesystem::exists(cleanedPath)) {
        // First run before any tasks are saved: keep existing state unchanged.
        return true;
    }

    std::ifstream inFile(cleanedPath);
    if (!inFile.is_open()) {
        setError(errorMessage, "Failed to open task file for reading: " + cleanedPath);
        return false;
    }

    std::vector<Task> loadedTasks;
    std::unordered_set<int> seenIds;
    int maxId = 0;
    std::size_t lineNumber = 0;
    std::size_t skippedLines = 0;
    std::string line;

    while (std::getline(inFile, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::string trimmed = trimWhitespace(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }

        std::vector<std::string> fields;
        if (!splitEscapedLine(line, fields) || fields.size() != 6) {
            ++skippedLines;
            continue;
        }

        int id = 0;
        int assignedUserId = 0;
        TaskStatus status = TaskStatus::Pending;

        if (!parseStrictInt(fields[0], id) || !isValidTaskId(id) ||
            seenIds.find(id) != seenIds.end()) {
            ++skippedLines;
            continue;
        }

        const std::string title = trimWhitespace(fields[1]);
        if (title.empty()) {
            ++skippedLines;
            continue;
        }

        if (!parseStrictInt(fields[3], assignedUserId) || assignedUserId < 0) {
            ++skippedLines;
            continue;
        }

        if (!stringToStatus(fields[4], status)) {
            ++skippedLines;
            continue;
        }

        const std::string createdAt = trimWhitespace(fields[5]);
        if (!isValidDateString(createdAt)) {
            ++skippedLines;
            continue;
        }

        Task task;
        task.id = id;
        task.title = title;
        task.description = trimWhitespace(fields[2]);
        task.assignedUserId = assignedUserId;
        task.status = status;
        task.createdAt = createdAt;

        seenIds.insert(id);
        loadedTasks.push_back(task);
        if (id > maxId) {
            maxId = id;
        }
    }

    if (inFile.bad()) {
        setError(errorMessage, "I/O error while reading task file: " + cleanedPath);
        return false;
    }

    tasks_ = std::move(loadedTasks);
    nextId_ = maxId + 1;

    if (skippedLines > 0) {
        setError(errorMessage,
                 "Warning: skipped " + std::to_string(skippedLines) +
                     " invalid line(s) while loading " + cleanedPath +
                     " (processed " + std::to_string(lineNumber) + " line(s)).");
    }

    return true;
}

void runTaskManagementMenu(TaskManager& manager,
                           const UserValidator& userValidator,
                           const std::string& dataFilePath,
                           std::istream& in,
                           std::ostream& out) {
    while (true) {
        out << "\n=== Task Management Menu ===\n"
            << "1. Create Task\n"
            << "2. Display All Tasks\n"
            << "3. Search Task by ID\n"
            << "4. Search Tasks by Title\n"
            << "5. Update Task\n"
            << "6. Update Task Status\n"
            << "7. Delete Task\n"
            << "8. Save Tasks\n"
            << "0. Back\n"
            << "Select an option: ";

        std::string choiceLine;
        if (!readLineSafe(in, choiceLine)) {
            out << "\nInput closed. Exiting Task Management menu.\n";
            return;
        }

        int choice = -1;
        if (!parseStrictInt(choiceLine, choice)) {
            out << "Invalid choice. Please enter a number between 0 and 8.\n";
            continue;
        }

        if (choice == 0) {
            return;
        }

        switch (choice) {
            case 1: {
                std::string title;
                std::string description;
                std::string userIdLine;
                std::string statusLine;

                out << "Enter task title: ";
                if (!readLineSafe(in, title)) return;
                out << "Enter task description: ";
                if (!readLineSafe(in, description)) return;
                out << "Enter assigned user ID (0 for unassigned): ";
                if (!readLineSafe(in, userIdLine)) return;

                int assignedUserId = 0;
                if (!trimWhitespace(userIdLine).empty() &&
                    !parseStrictInt(userIdLine, assignedUserId)) {
                    out << "Error: Assigned user ID must be a valid integer.\n";
                    break;
                }

                out << "Initial status [1=Pending, 2=In Progress, 3=Completed] (Enter for Pending): ";
                if (!readLineSafe(in, statusLine)) return;

                TaskStatus initialStatus = TaskStatus::Pending;
                if (!trimWhitespace(statusLine).empty() &&
                    !stringToStatus(statusLine, initialStatus)) {
                    out << "Error: Invalid status selection.\n";
                    break;
                }

                std::string error;
                int createdId = 0;
                if (manager.createTask(title, description, assignedUserId,
                                       initialStatus, userValidator, &error, &createdId)) {
                    out << "Task created successfully with ID #" << createdId << ".\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }
            case 2: {
                manager.displayAllTasks(out);
                break;
            }
            case 3: {
                int taskId = 0;
                if (!promptInt(in, out, "Enter task ID to search: ", taskId)) {
                    break;
                }
                const Task* task = manager.findTaskById(taskId);
                if (task == nullptr) {
                    out << "No task found with ID #" << taskId << ".\n";
                } else {
                    manager.displayTaskDetails(*task, out);
                }
                break;
            }
            case 4: {
                std::string query;
                out << "Enter title keyword to search: ";
                if (!readLineSafe(in, query)) return;
                const std::vector<Task> matches = manager.searchTasksByTitle(query);
                if (matches.empty()) {
                    out << "No tasks matched \"" << trimWhitespace(query) << "\".\n";
                } else {
                    manager.displayTasks(matches, "Search Results", out);
                }
                break;
            }
            case 5: {
                int taskId = 0;
                if (!promptInt(in, out, "Enter task ID to update: ", taskId)) {
                    break;
                }
                const Task* existing = manager.findTaskById(taskId);
                if (existing == nullptr) {
                    out << "No task found with ID #" << taskId << ".\n";
                    break;
                }

                manager.displayTaskDetails(*existing, out);
                out << "Leave a field empty to keep its current value.\n";

                std::string newTitle;
                std::string newDescription;
                std::string newUserIdLine;
                std::string newStatusLine;

                out << "New title: ";
                if (!readLineSafe(in, newTitle)) return;
                out << "New description: ";
                if (!readLineSafe(in, newDescription)) return;
                out << "New assigned user ID (0 for unassigned): ";
                if (!readLineSafe(in, newUserIdLine)) return;
                out << "New status [1=Pending, 2=In Progress, 3=Completed]: ";
                if (!readLineSafe(in, newStatusLine)) return;

                const std::string finalTitle =
                    trimWhitespace(newTitle).empty() ? existing->title : newTitle;
                const std::string finalDescription =
                    trimWhitespace(newDescription).empty() ? existing->description : newDescription;

                int finalUserId = existing->assignedUserId;
                if (!trimWhitespace(newUserIdLine).empty() &&
                    !parseStrictInt(newUserIdLine, finalUserId)) {
                    out << "Error: Assigned user ID must be a valid integer.\n";
                    break;
                }

                TaskStatus finalStatus = existing->status;
                if (!trimWhitespace(newStatusLine).empty() &&
                    !stringToStatus(newStatusLine, finalStatus)) {
                    out << "Error: Invalid status selection.\n";
                    break;
                }

                std::string error;
                if (manager.updateTask(taskId, finalTitle, finalDescription,
                                       finalUserId, finalStatus, userValidator, &error)) {
                    out << "Task #" << taskId << " updated successfully.\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }
            case 6: {
                int taskId = 0;
                if (!promptInt(in, out, "Enter task ID to change status: ", taskId)) {
                    break;
                }
                std::string statusLine;
                out << "Enter new status [1=Pending, 2=In Progress, 3=Completed]: ";
                if (!readLineSafe(in, statusLine)) return;

                std::string error;
                if (manager.updateTaskStatusFromString(taskId, statusLine, &error)) {
                    out << "Status updated for task #" << taskId << ".\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }
            case 7: {
                int taskId = 0;
                if (!promptInt(in, out, "Enter task ID to delete: ", taskId)) {
                    break;
                }
                const Task* existing = manager.findTaskById(taskId);
                if (existing == nullptr) {
                    out << "No task found with ID #" << taskId << ".\n";
                    break;
                }

                manager.displayTaskDetails(*existing, out);
                std::string confirm;
                out << "Are you sure you want to delete this task? (y/n): ";
                if (!readLineSafe(in, confirm)) return;

                const std::string normalizedConfirm = toLowerCopy(trimWhitespace(confirm));
                if (normalizedConfirm != "y" && normalizedConfirm != "yes") {
                    out << "Deletion cancelled.\n";
                    break;
                }

                std::string error;
                if (manager.deleteTask(taskId, &error)) {
                    out << "Task #" << taskId << " deleted successfully.\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }
            case 8: {
                std::string error;
                if (manager.saveToFile(dataFilePath, &error)) {
                    out << "Tasks saved successfully to " << dataFilePath << ".\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }
            default: {
                out << "Invalid choice. Please enter a number between 0 and 8.\n";
                break;
            }
        }
    }
}

}  // namespace grupi10
