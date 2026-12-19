#include "priorities.h"
#include "reports.h"
#include "tasks.h"
#include "users.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

using namespace grupi10;

std::string toLowerText(const std::string& text) {
    std::string lowered = text;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return lowered;
}

std::string clipText(const std::string& text, std::size_t maxWidth) {
    if (text.size() <= maxWidth) {
        return text;
    }
    if (maxWidth <= 3) {
        return text.substr(0, maxWidth);
    }
    return text.substr(0, maxWidth - 3) + "...";
}

bool parseIntInput(const std::string& raw, int& outValue) {
    const std::string trimmed = trimWhitespace(raw);
    if (trimmed.empty()) {
        return false;
    }
    errno = 0;
    char* endPtr = nullptr;
    const long parsed = std::strtol(trimmed.c_str(), &endPtr, 10);
    if (errno == ERANGE || endPtr != trimmed.c_str() + trimmed.size()) {
        return false;
    }
    if (parsed < std::numeric_limits<int>::min() ||
        parsed > std::numeric_limits<int>::max()) {
        return false;
    }
    outValue = static_cast<int>(parsed);
    return true;
}

// Accepts "To Do" / "todo" as friendly aliases for TaskStatus::Pending.
bool parseTaskStatusInput(const std::string& text, TaskStatus& outStatus) {
    const std::string normalized = toLowerText(trimWhitespace(text));
    if (normalized == "to do" || normalized == "todo" || normalized == "to_do") {
        outStatus = TaskStatus::Pending;
        return true;
    }
    return stringToStatus(text, outStatus);
}

std::string displayStatusLabel(TaskStatus status) {
    if (status == TaskStatus::Pending) {
        return "To Do";
    }
    return statusToString(status);
}

std::string formatUserLabel(const UserManager& users, int userId) {
    if (userId == 0) {
        return "Unassigned";
    }
    const User* user = users.findUserById(userId);
    if (user == nullptr) {
        return "User #" + std::to_string(userId);
    }
    return user->name + " (#" + std::to_string(userId) + ")";
}

std::string formatDeadlineLabel(const Task& task,
                                const PriorityManager& priorities,
                                const std::string& today,
                                const TaskCompletedPredicate& isCompleted) {
    const TaskPriorityInfo* meta = priorities.findByTaskId(task.id);
    if (meta == nullptr || meta->deadline.empty()) {
        return "Not set";
    }
    if (isCompleted && isCompleted(task.id)) {
        return meta->deadline + " (Done)";
    }
    int daysLeft = 0;
    if (!PriorityManager::calculateDaysBetween(today, meta->deadline, daysLeft)) {
        return meta->deadline;
    }
    if (daysLeft < 0) {
        return meta->deadline + " (OVERDUE)";
    }
    if (daysLeft == 0) {
        return meta->deadline + " (Today)";
    }
    if (daysLeft <= DEFAULT_UPCOMING_DAYS) {
        return meta->deadline + " (" + std::to_string(daysLeft) + "d)";
    }
    return meta->deadline;
}

void displayCombinedTaskList(const std::vector<Task>& taskList,
                             const std::string& heading,
                             const UserManager& users,
                             const PriorityManager& priorities,
                             std::ostream& out = std::cout) {
    out << "\n=== " << heading << " ===\n";
    if (taskList.empty()) {
        out << "No matching tasks found.\n";
        return;
    }

    const std::string today = PriorityManager::getCurrentDate();
    TaskCompletedPredicate isCompleted = [&](int id) {
        for (const auto& t : taskList) {
            if (t.id == id) {
                return t.status == TaskStatus::Completed;
            }
        }
        return false;
    };

    out << std::left
        << std::setw(6) << "ID"
        << std::setw(24) << "Title"
        << std::setw(18) << "Assigned To"
        << std::setw(13) << "Status"
        << std::setw(10) << "Priority"
        << "Deadline" << '\n'
        << std::string(93, '-') << '\n';

    for (const auto& task : taskList) {
        const TaskPriorityInfo* meta = priorities.findByTaskId(task.id);
        const std::string priorityLabel = meta != nullptr ? priorityToString(meta->priority) : "Not set";

        out << std::left
            << std::setw(6) << ("#" + std::to_string(task.id))
            << std::setw(24) << clipText(task.title, 22)
            << std::setw(18) << clipText(formatUserLabel(users, task.assignedUserId), 16)
            << std::setw(13) << displayStatusLabel(task.status)
            << std::setw(10) << priorityLabel
            << formatDeadlineLabel(task, priorities, today, isCompleted) << '\n';
    }
}

void removeOrphanedPriorities(const TaskManager& tasks, PriorityManager& priorities) {
    std::vector<int> orphanIds;
    for (const auto& record : priorities.getAllRecords()) {
        if (!tasks.taskExists(record.taskId)) {
            orphanIds.push_back(record.taskId);
        }
    }
    for (int id : orphanIds) {
        priorities.removeRecord(id);
    }
}

void loadAllData(UserManager& users, TaskManager& tasks, PriorityManager& priorities) {
    std::string error;
    if (std::filesystem::exists(DEFAULT_USERS_FILE)) {
        if (!users.loadFromFile(DEFAULT_USERS_FILE, &error)) {
            std::cout << "Warning: " << error << '\n';
        }
    }
    if (std::filesystem::exists(DEFAULT_TASKS_FILE)) {
        if (!tasks.loadFromFile(DEFAULT_TASKS_FILE, &error)) {
            std::cout << "Warning: " << error << '\n';
        }
    }
    if (std::filesystem::exists(DEFAULT_PRIORITIES_FILE)) {
        if (!priorities.loadFromFile(DEFAULT_PRIORITIES_FILE, &error)) {
            std::cout << "Warning: " << error << '\n';
        }
    }
}

bool saveAllData(const UserManager& users,
                 const TaskManager& tasks,
                 const PriorityManager& priorities) {
    bool ok = true;
    std::string error;
    if (!users.saveToFile(DEFAULT_USERS_FILE, &error)) {
        std::cout << "Error saving users: " << error << '\n';
        ok = false;
    }
    if (!tasks.saveToFile(DEFAULT_TASKS_FILE, &error)) {
        std::cout << "Error saving tasks: " << error << '\n';
        ok = false;
    }
    if (!priorities.saveToFile(DEFAULT_PRIORITIES_FILE, &error)) {
        std::cout << "Error saving priorities: " << error << '\n';
        ok = false;
    }
    if (ok) {
        std::cout << "All data saved successfully.\n";
    }
    return ok;
}

void runSearchAndFilterMenu(const UserManager& users,
                            const TaskManager& tasks,
                            const PriorityManager& priorities) {
    TaskCompletedPredicate isCompleted = [&tasks](int id) {
        const Task* task = tasks.findTaskById(id);
        return task != nullptr && task->status == TaskStatus::Completed;
    };

    while (true) {
        std::cout << "\n===== Search and Filter Tasks =====\n"
                  << "1. Search by keyword (title or description)\n"
                  << "2. Filter by assigned user ID (0 = Unassigned)\n"
                  << "3. Filter by status (To Do / In Progress / Completed)\n"
                  << "4. Filter by priority (Low / Medium / High)\n"
                  << "5. Show overdue tasks\n"
                  << "6. Show upcoming deadlines\n"
                  << "7. Show tasks sorted by priority (High to Low)\n"
                  << "8. Show tasks sorted by deadline (Earliest first)\n"
                  << "0. Back to main menu\n"
                  << "Select an option: ";

        std::string line;
        if (!std::getline(std::cin, line)) {
            return;
        }
        int choice = -1;
        if (!parseIntInput(line, choice)) {
            std::cout << "Invalid choice. Please enter a number between 0 and 8.\n";
            continue;
        }

        switch (choice) {
            case 0:
                return;

            case 1: {
                std::cout << "Enter keyword: ";
                std::string keyword;
                if (!std::getline(std::cin, keyword)) return;
                const std::string query = toLowerText(trimWhitespace(keyword));
                if (query.empty()) {
                    std::cout << "Error: Keyword cannot be empty.\n";
                    break;
                }
                std::vector<Task> matches;
                for (const auto& task : tasks.getAllTasks()) {
                    if (toLowerText(task.title).find(query) != std::string::npos ||
                        toLowerText(task.description).find(query) != std::string::npos) {
                        matches.push_back(task);
                    }
                }
                displayCombinedTaskList(matches, "Search Results for \"" + trimWhitespace(keyword) + "\"",
                                        users, priorities);
                break;
            }

            case 2: {
                std::cout << "Enter user ID (0 = Unassigned): ";
                std::string idLine;
                if (!std::getline(std::cin, idLine)) return;
                int userId = 0;
                if (!parseIntInput(idLine, userId) || userId < 0) {
                    std::cout << "Error: Please enter 0 or a positive user ID.\n";
                    break;
                }
                const std::vector<Task> matches = tasks.getTasksByUser(userId);
                displayCombinedTaskList(matches, "Tasks for " + formatUserLabel(users, userId),
                                        users, priorities);
                break;
            }

            case 3: {
                std::cout << "Enter status [1=To Do, 2=In Progress, 3=Completed]: ";
                std::string statusLine;
                if (!std::getline(std::cin, statusLine)) return;
                TaskStatus status = TaskStatus::Pending;
                if (!parseTaskStatusInput(statusLine, status)) {
                    std::cout << "Error: Invalid status selection.\n";
                    break;
                }
                displayCombinedTaskList(tasks.getTasksByStatus(status),
                                        "Tasks with Status: " + displayStatusLabel(status),
                                        users, priorities);
                break;
            }

            case 4: {
                std::cout << "Enter priority [1=Low, 2=Medium, 3=High]: ";
                std::string priorityLine;
                if (!std::getline(std::cin, priorityLine)) return;
                Priority priority = Priority::Medium;
                if (!stringToPriority(priorityLine, priority)) {
                    std::cout << "Error: Invalid priority selection.\n";
                    break;
                }
                std::vector<Task> matches;
                for (int id : priorities.getTaskIdsByPriority(priority)) {
                    const Task* task = tasks.findTaskById(id);
                    if (task != nullptr) {
                        matches.push_back(*task);
                    }
                }
                displayCombinedTaskList(matches, priorityToString(priority) + "-Priority Tasks",
                                        users, priorities);
                break;
            }

            case 5: {
                std::vector<Task> matches;
                for (int id : priorities.getOverdueTaskIds("", isCompleted)) {
                    const Task* task = tasks.findTaskById(id);
                    if (task != nullptr) {
                        matches.push_back(*task);
                    }
                }
                displayCombinedTaskList(matches, "Overdue Tasks", users, priorities);
                break;
            }

            case 6: {
                std::cout << "Show deadlines within how many days (default "
                          << DEFAULT_UPCOMING_DAYS << "): ";
                std::string daysLine;
                if (!std::getline(std::cin, daysLine)) return;
                int daysAhead = DEFAULT_UPCOMING_DAYS;
                if (!trimWhitespace(daysLine).empty()) {
                    if (!parseIntInput(daysLine, daysAhead) || daysAhead < 0) {
                        std::cout << "Error: Please enter a non-negative number of days.\n";
                        break;
                    }
                }
                std::vector<Task> matches;
                for (int id : priorities.getUpcomingTaskIds(daysAhead, "", isCompleted)) {
                    const Task* task = tasks.findTaskById(id);
                    if (task != nullptr) {
                        matches.push_back(*task);
                    }
                }
                displayCombinedTaskList(matches,
                                        "Upcoming Deadlines (Next " + std::to_string(daysAhead) + " Days)",
                                        users, priorities);
                break;
            }

            case 7: {
                std::vector<Task> sorted;
                const auto& all = tasks.getAllTasks();
                sorted.assign(all.begin(), all.end());
                std::sort(sorted.begin(), sorted.end(), [&](const Task& a, const Task& b) {
                    const TaskPriorityInfo* pa = priorities.findByTaskId(a.id);
                    const TaskPriorityInfo* pb = priorities.findByTaskId(b.id);
                    const int rankA = pa != nullptr ? PriorityManager::priorityRank(pa->priority) : 0;
                    const int rankB = pb != nullptr ? PriorityManager::priorityRank(pb->priority) : 0;
                    if (rankA != rankB) {
                        return rankA > rankB;
                    }
                    return a.id < b.id;
                });
                displayCombinedTaskList(sorted, "All Tasks Sorted by Priority (High to Low)",
                                        users, priorities);
                break;
            }

            case 8: {
                std::vector<Task> sorted;
                const auto& all = tasks.getAllTasks();
                sorted.assign(all.begin(), all.end());
                std::sort(sorted.begin(), sorted.end(), [&](const Task& a, const Task& b) {
                    const TaskPriorityInfo* pa = priorities.findByTaskId(a.id);
                    const TaskPriorityInfo* pb = priorities.findByTaskId(b.id);
                    const std::string da = pa != nullptr ? pa->deadline : "";
                    const std::string db = pb != nullptr ? pb->deadline : "";
                    if (da.empty() != db.empty()) {
                        return !da.empty();
                    }
                    if (!da.empty() && da != db) {
                        return da < db;
                    }
                    return a.id < b.id;
                });
                displayCombinedTaskList(sorted, "All Tasks Sorted by Deadline (Earliest First)",
                                        users, priorities);
                break;
            }

            default:
                std::cout << "Invalid choice. Please enter a number between 0 and 8.\n";
                break;
        }
    }
}

void runQuickCreateTask(const UserManager& users,
                        TaskManager& tasks,
                        PriorityManager& priorities) {
    std::cout << "\n===== Quick Create Task (Full Details) =====\n";

    std::cout << "Title: ";
    std::string title;
    if (!std::getline(std::cin, title)) return;
    if (!isValidTaskTitle(title)) {
        std::cout << "Error: Task title cannot be empty.\n";
        return;
    }

    std::cout << "Description: ";
    std::string description;
    if (!std::getline(std::cin, description)) return;

    if (!users.isEmpty()) {
        users.displayAllUsers();
    }
    std::cout << "Assign to user ID (0 = Unassigned): ";
    std::string userLine;
    if (!std::getline(std::cin, userLine)) return;
    int assignedUserId = 0;
    if (!parseIntInput(userLine, assignedUserId) || assignedUserId < 0) {
        std::cout << "Error: Please enter 0 or a positive user ID.\n";
        return;
    }
    auto userValidator = [&users](int id) { return users.userExists(id); };
    std::string error;
    if (!isValidAssignedUserId(assignedUserId, userValidator, &error)) {
        std::cout << "Error: " << error << '\n';
        return;
    }

    std::cout << "Initial status [1=To Do, 2=In Progress, 3=Completed] (default 1): ";
    std::string statusLine;
    if (!std::getline(std::cin, statusLine)) return;
    TaskStatus status = TaskStatus::Pending;
    if (!trimWhitespace(statusLine).empty() && !parseTaskStatusInput(statusLine, status)) {
        std::cout << "Error: Invalid status selection.\n";
        return;
    }

    std::cout << "Priority [1=Low, 2=Medium, 3=High] (default 2): ";
    std::string priorityLine;
    if (!std::getline(std::cin, priorityLine)) return;
    Priority priority = Priority::Medium;
    if (!trimWhitespace(priorityLine).empty() && !stringToPriority(priorityLine, priority)) {
        std::cout << "Error: Invalid priority selection.\n";
        return;
    }

    std::cout << "Deadline (YYYY-MM-DD, optional - press Enter to skip): ";
    std::string deadlineLine;
    if (!std::getline(std::cin, deadlineLine)) return;
    const std::string deadline = trimWhitespace(deadlineLine);
    if (!PriorityManager::isValidDeadlineDate(deadline, true)) {
        std::cout << "Error: Invalid deadline date. Use a real calendar date in YYYY-MM-DD format.\n";
        return;
    }

    int createdTaskId = 0;
    if (!tasks.createTask(title, description, assignedUserId, status,
                          userValidator, &error, &createdTaskId)) {
        std::cout << "Error creating task: " << error << '\n';
        return;
    }

    auto taskValidator = [&tasks](int id) { return tasks.taskExists(id); };
    if (!priorities.setTaskPriorityAndDeadline(createdTaskId, priority, deadline,
                                               taskValidator, &error)) {
        std::cout << "Task #" << createdTaskId << " created, but priority/deadline failed: "
                  << error << '\n';
        return;
    }

    std::cout << "Task #" << createdTaskId << " created successfully ("
              << displayStatusLabel(status) << ", "
              << priorityToString(priority) << " priority"
              << (deadline.empty() ? ", no deadline" : (", due " + deadline))
              << ").\n";
}

}  // namespace

int main() {
    UserManager users;
    TaskManager tasks;
    PriorityManager priorities;

    loadAllData(users, tasks, priorities);

    auto userValidator = [&users](int id) { return users.userExists(id); };
    auto taskValidator = [&tasks](int id) { return tasks.taskExists(id); };
    TaskCompletedPredicate isCompleted = [&tasks](int id) {
        const Task* task = tasks.findTaskById(id);
        return task != nullptr && task->status == TaskStatus::Completed;
    };

    std::cout << "==============================================\n"
              << "   Group 10 - Task Management System (C++)\n"
              << "==============================================\n";

    while (true) {
        std::cout << "\n========== Main Menu ==========\n"
                  << "1. User Management\n"
                  << "2. Task Management\n"
                  << "3. Priorities and Deadlines\n"
                  << "4. Reports and Statistics\n"
                  << "5. View All Tasks (Combined Details)\n"
                  << "6. Search and Filter Tasks\n"
                  << "7. Quick Create Task (Full Details)\n"
                  << "8. Save All Data\n"
                  << "0. Save and Exit\n"
                  << "Select an option: ";

        std::string choiceLine;
        if (!std::getline(std::cin, choiceLine)) {
            break;
        }

        int choice = -1;
        if (!parseIntInput(choiceLine, choice)) {
            std::cout << "Invalid choice. Please enter a number between 0 and 8.\n";
            continue;
        }

        switch (choice) {
            case 0:
                saveAllData(users, tasks, priorities);
                std::cout << "Goodbye!\n";
                return 0;

            case 1:
                runUserManagementMenu(users, DEFAULT_USERS_FILE);
                break;

            case 2:
                runTaskManagementMenu(tasks, userValidator, DEFAULT_TASKS_FILE);
                removeOrphanedPriorities(tasks, priorities);
                break;

            case 3:
                runPriorityDeadlineMenu(priorities, taskValidator, isCompleted, DEFAULT_PRIORITIES_FILE);
                break;

            case 4:
                runReportsMenu(users, tasks, priorities, DEFAULT_REPORT_FILE);
                break;

            case 5:
                displayCombinedTaskList(tasks.getAllTasks(), "All Tasks (Combined Details)",
                                        users, priorities);
                break;

            case 6:
                runSearchAndFilterMenu(users, tasks, priorities);
                break;

            case 7:
                runQuickCreateTask(users, tasks, priorities);
                break;

            case 8:
                saveAllData(users, tasks, priorities);
                break;

            default:
                std::cout << "Invalid choice. Please enter a number between 0 and 8.\n";
                break;
        }
    }

    return 0;
}
