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

}  // namespace grupi10
