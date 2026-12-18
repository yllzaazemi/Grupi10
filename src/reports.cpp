#include "reports.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

namespace grupi10 {

namespace {

void setReportError(std::string* errorMessage, const std::string& message) {
    if (errorMessage != nullptr) {
        *errorMessage = message;
    }
}

std::string resolveReportDate(const std::string& referenceDate) {
    const std::string trimmed = trimWhitespace(referenceDate);
    return trimmed.empty() ? PriorityManager::getCurrentDate() : trimmed;
}

double computePercentage(std::size_t part, std::size_t total) {
    if (total == 0) {
        return 0.0;
    }
    return (static_cast<double>(part) * 100.0) / static_cast<double>(total);
}

std::string truncateText(const std::string& text, std::size_t maxWidth) {
    if (text.size() <= maxWidth) {
        return text;
    }
    if (maxWidth <= 3) {
        return text.substr(0, maxWidth);
    }
    return text.substr(0, maxWidth - 3) + "...";
}

bool parseMenuInt(const std::string& raw, int& outValue) {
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

TaskCompletedPredicate makeCompletedPredicate(const TaskManager& tasks) {
    return [&tasks](int taskId) {
        const Task* task = tasks.findTaskById(taskId);
        return task != nullptr && task->status == TaskStatus::Completed;
    };
}

}  // namespace

ProjectStatistics calculateProjectStatistics(const UserManager& users,
                                             const TaskManager& tasks,
                                             const PriorityManager& priorities,
                                             const std::string& referenceDate,
                                             int upcomingDays) {
    ProjectStatistics stats;
    stats.totalUsers = users.getUserCount();
    const auto& allTasks = tasks.getAllTasks();
    stats.totalTasks = allTasks.size();

    const std::string effectiveDate = resolveReportDate(referenceDate);
    const TaskCompletedPredicate isCompleted = makeCompletedPredicate(tasks);

    for (const auto& task : allTasks) {
        switch (task.status) {
            case TaskStatus::Pending:
                ++stats.pendingTasks;
                break;
            case TaskStatus::InProgress:
                ++stats.inProgressTasks;
                break;
            case TaskStatus::Completed:
                ++stats.completedTasks;
                break;
        }

        if (task.assignedUserId == 0) {
            ++stats.unassignedTasks;
        }

        const TaskPriorityInfo* meta = priorities.findByTaskId(task.id);
        if (meta == nullptr) {
            ++stats.unsetPriorityTasks;
        } else {
            switch (meta->priority) {
                case Priority::Low:
                    ++stats.lowPriorityTasks;
                    break;
                case Priority::Medium:
                    ++stats.mediumPriorityTasks;
                    break;
                case Priority::High:
                    ++stats.highPriorityTasks;
                    break;
            }

            if (!meta->deadline.empty()) {
                ++stats.tasksWithDeadlines;
                if (priorities.isTaskOverdue(task.id, effectiveDate, isCompleted)) {
                    ++stats.overdueTasks;
                } else if (upcomingDays >= 0 &&
                           priorities.isTaskUpcoming(task.id, upcomingDays, effectiveDate, isCompleted)) {
                    ++stats.upcomingTasks;
                }
            }
        }
    }

    stats.completionPercentage = computePercentage(stats.completedTasks, stats.totalTasks);
    return stats;
}

std::vector<UserStatistics> calculateUserStatistics(const UserManager& users,
                                                    const TaskManager& tasks,
                                                    const PriorityManager& priorities,
                                                    const std::string& referenceDate) {
    std::vector<UserStatistics> results;
    const auto& allUsers = users.getAllUsers();
    results.reserve(allUsers.size());

    const std::string effectiveDate = resolveReportDate(referenceDate);
    const TaskCompletedPredicate isCompleted = makeCompletedPredicate(tasks);

    for (const auto& user : allUsers) {
        UserStatistics entry;
        entry.userId = user.id;
        entry.userName = user.name;
        entry.userRole = user.role;

        const std::vector<Task> assigned = tasks.getTasksByUser(user.id);
        entry.totalAssigned = assigned.size();

        for (const auto& task : assigned) {
            switch (task.status) {
                case TaskStatus::Pending:
                    ++entry.pendingTasks;
                    break;
                case TaskStatus::InProgress:
                    ++entry.inProgressTasks;
                    break;
                case TaskStatus::Completed:
                    ++entry.completedTasks;
                    break;
            }

            const TaskPriorityInfo* meta = priorities.findByTaskId(task.id);
            if (meta != nullptr && meta->priority == Priority::High) {
                ++entry.highPriorityTasks;
            }
            if (priorities.isTaskOverdue(task.id, effectiveDate, isCompleted)) {
                ++entry.overdueTasks;
            }
        }

        entry.completionPercentage = computePercentage(entry.completedTasks, entry.totalAssigned);
        results.push_back(entry);
    }

    return results;
}

std::string formatProgressBar(double percentage, std::size_t width) {
    const double clamped = std::max(0.0, std::min(100.0, percentage));
    const std::size_t filled = static_cast<std::size_t>((clamped / 100.0) * static_cast<double>(width) + 0.5);

    std::ostringstream oss;
    oss << '[';
    for (std::size_t i = 0; i < width; ++i) {
        oss << (i < filled ? '#' : '-');
    }
    oss << "] " << std::fixed << std::setprecision(1) << clamped << '%';
    return oss.str();
}

void displayProjectSummary(const ProjectStatistics& stats, std::ostream& out) {
    out << "\n=== Project Summary & Progress ===\n"
        << "Total Team Members : " << stats.totalUsers << '\n'
        << "Total Tasks        : " << stats.totalTasks << '\n'
        << "  To Do (Pending)  : " << stats.pendingTasks << '\n'
        << "  In Progress      : " << stats.inProgressTasks << '\n'
        << "  Completed        : " << stats.completedTasks << '\n'
        << "  Unassigned       : " << stats.unassignedTasks << '\n'
        << "Completion Rate    : " << formatProgressBar(stats.completionPercentage) << '\n';
}

void displayPriorityBreakdown(const ProjectStatistics& stats, std::ostream& out) {
    out << "\n=== Priority Breakdown ===\n"
        << "High Priority      : " << stats.highPriorityTasks << '\n'
        << "Medium Priority    : " << stats.mediumPriorityTasks << '\n'
        << "Low Priority       : " << stats.lowPriorityTasks << '\n'
        << "Priority Not Set   : " << stats.unsetPriorityTasks << '\n';
}

void displayDeadlineOverview(const TaskManager& tasks,
                             const PriorityManager& priorities,
                             const std::string& referenceDate,
                             int upcomingDays,
                             std::ostream& out) {
    const std::string effectiveDate = resolveReportDate(referenceDate);
    const TaskCompletedPredicate isCompleted = makeCompletedPredicate(tasks);

    std::vector<TaskPriorityInfo> overdue;
    std::vector<TaskPriorityInfo> upcoming;
    for (const auto& task : tasks.getAllTasks()) {
        const TaskPriorityInfo* meta = priorities.findByTaskId(task.id);
        if (meta == nullptr || meta->deadline.empty()) {
            continue;
        }
        if (priorities.isTaskOverdue(task.id, effectiveDate, isCompleted)) {
            overdue.push_back(*meta);
        } else if (upcomingDays >= 0 &&
                   priorities.isTaskUpcoming(task.id, upcomingDays, effectiveDate, isCompleted)) {
            upcoming.push_back(*meta);
        }
    }

    auto byDate = [](const TaskPriorityInfo& a, const TaskPriorityInfo& b) {
        if (a.deadline != b.deadline) {
            return a.deadline < b.deadline;
        }
        return a.taskId < b.taskId;
    };
    std::sort(overdue.begin(), overdue.end(), byDate);
    std::sort(upcoming.begin(), upcoming.end(), byDate);

    out << "\n=== Deadline Overview (as of " << effectiveDate << ") ===\n"
        << "Overdue Tasks      : " << overdue.size() << '\n';
    for (const auto& record : overdue) {
        const Task* task = tasks.findTaskById(record.taskId);
        const std::string title = task != nullptr ? truncateText(task->title, 28) : "(unknown)";
        out << "  - [#" << record.taskId << "] " << title
            << " | " << priorityToString(record.priority)
            << " | Due: " << record.deadline << '\n';
    }

    out << "Upcoming (" << upcomingDays << " days)  : " << upcoming.size() << '\n';
    for (const auto& record : upcoming) {
        const Task* task = tasks.findTaskById(record.taskId);
        const std::string title = task != nullptr ? truncateText(task->title, 28) : "(unknown)";
        out << "  - [#" << record.taskId << "] " << title
            << " | " << priorityToString(record.priority)
            << " | Due: " << record.deadline << '\n';
    }
}

void displayUserStatistics(const std::vector<UserStatistics>& userStats,
                           std::ostream& out) {
    out << "\n=== Individual User Statistics ===\n";
    if (userStats.empty()) {
        out << "No team members found.\n";
        return;
    }

    out << std::left
        << std::setw(6) << "ID"
        << std::setw(20) << "Name"
        << std::setw(8) << "Total"
        << std::setw(8) << "ToDo"
        << std::setw(8) << "Doing"
        << std::setw(8) << "Done"
        << std::setw(8) << "Overdue"
        << "Progress" << '\n'
        << std::string(80, '-') << '\n';

    for (const auto& entry : userStats) {
        std::ostringstream pct;
        pct << std::fixed << std::setprecision(1) << entry.completionPercentage << '%';

        out << std::left
            << std::setw(6) << ("#" + std::to_string(entry.userId))
            << std::setw(20) << truncateText(entry.userName, 18)
            << std::setw(8) << entry.totalAssigned
            << std::setw(8) << entry.pendingTasks
            << std::setw(8) << entry.inProgressTasks
            << std::setw(8) << entry.completedTasks
            << std::setw(8) << entry.overdueTasks
            << pct.str() << '\n';
    }
}

void displayFullReport(const UserManager& users,
                       const TaskManager& tasks,
                       const PriorityManager& priorities,
                       const std::string& referenceDate,
                       int upcomingDays,
                       std::ostream& out) {
    const std::string effectiveDate = resolveReportDate(referenceDate);
    const ProjectStatistics projectStats =
        calculateProjectStatistics(users, tasks, priorities, effectiveDate, upcomingDays);
    const std::vector<UserStatistics> userStats =
        calculateUserStatistics(users, tasks, priorities, effectiveDate);

    out << "\n============================================================\n"
        << "       GROUP 10 - TASK MANAGEMENT SYSTEM REPORT\n"
        << "                  Date: " << effectiveDate << '\n'
        << "============================================================\n";
    displayProjectSummary(projectStats, out);
    displayPriorityBreakdown(projectStats, out);
    displayDeadlineOverview(tasks, priorities, effectiveDate, upcomingDays, out);
    displayUserStatistics(userStats, out);
    out << "============================================================\n";
}

bool exportReportToFile(const UserManager& users,
                        const TaskManager& tasks,
                        const PriorityManager& priorities,
                        const std::string& filePath,
                        const std::string& referenceDate,
                        int upcomingDays,
                        std::string* errorMessage) {
    try {
        const std::filesystem::path targetPath(filePath);
        if (targetPath.has_parent_path()) {
            std::filesystem::create_directories(targetPath.parent_path());
        }
    } catch (const std::filesystem::filesystem_error& ex) {
        setReportError(errorMessage, std::string("Failed to create report directory: ") + ex.what());
        return false;
    }

    std::ofstream outFile(filePath, std::ios::trunc);
    if (!outFile.is_open()) {
        setReportError(errorMessage, "Could not open report file for writing: " + filePath);
        return false;
    }

    displayFullReport(users, tasks, priorities, referenceDate, upcomingDays, outFile);
    if (!outFile.good()) {
        setReportError(errorMessage, "Failed while writing report to: " + filePath);
        return false;
    }
    return true;
}

void runReportsMenu(const UserManager& users,
                    const TaskManager& tasks,
                    const PriorityManager& priorities,
                    const std::string& reportFilePath,
                    std::istream& in,
                    std::ostream& out) {
    while (true) {
        out << "\n===== Reports and Statistics =====\n"
            << "1. Project summary and progress\n"
            << "2. Priority breakdown\n"
            << "3. Deadline overview (overdue & upcoming)\n"
            << "4. Individual user statistics\n"
            << "5. View full project report\n"
            << "6. Export full report to file\n"
            << "0. Back to main menu\n"
            << "Select an option: ";

        std::string line;
        if (!std::getline(in, line)) {
            return;
        }

        int choice = -1;
        if (!parseMenuInt(line, choice)) {
            out << "Invalid choice. Please enter a number between 0 and 6.\n";
            continue;
        }

        switch (choice) {
            case 0:
                return;

            case 1: {
                const ProjectStatistics stats = calculateProjectStatistics(users, tasks, priorities);
                displayProjectSummary(stats, out);
                break;
            }

            case 2: {
                const ProjectStatistics stats = calculateProjectStatistics(users, tasks, priorities);
                displayPriorityBreakdown(stats, out);
                break;
            }

            case 3: {
                displayDeadlineOverview(tasks, priorities, "", DEFAULT_UPCOMING_DAYS, out);
                break;
            }

            case 4: {
                const auto userStats = calculateUserStatistics(users, tasks, priorities);
                displayUserStatistics(userStats, out);
                break;
            }

            case 5: {
                displayFullReport(users, tasks, priorities, "", DEFAULT_UPCOMING_DAYS, out);
                break;
            }

            case 6: {
                std::string error;
                if (exportReportToFile(users, tasks, priorities, reportFilePath,
                                       "", DEFAULT_UPCOMING_DAYS, &error)) {
                    out << "Report exported successfully to " << reportFilePath << ".\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }

            default:
                out << "Invalid choice. Please enter a number between 0 and 6.\n";
                break;
        }
    }
}

}  // namespace grupi10
