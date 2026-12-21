#ifndef REPORTS_H
#define REPORTS_H

#include "priorities.h"
#include "tasks.h"
#include "users.h"

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

namespace grupi10 {

// Default output file when exporting a full text report.
constexpr const char* DEFAULT_REPORT_FILE = "data/report.txt";

// Aggregated statistics across the entire Group 10 project.
struct ProjectStatistics {
    std::size_t totalUsers = 0;
    std::size_t totalTasks = 0;
    std::size_t pendingTasks = 0;     // To Do (TaskStatus::Pending)
    std::size_t inProgressTasks = 0;
    std::size_t completedTasks = 0;
    std::size_t unfinishedTasks = 0;  // Pending + In Progress
    std::size_t unassignedTasks = 0;

    std::size_t lowPriorityTasks = 0;
    std::size_t mediumPriorityTasks = 0;
    std::size_t highPriorityTasks = 0;
    std::size_t unsetPriorityTasks = 0;

    double lowPriorityPercentage = 0.0;
    double mediumPriorityPercentage = 0.0;
    double highPriorityPercentage = 0.0;
    double unsetPriorityPercentage = 0.0;

    std::size_t tasksWithDeadlines = 0;
    std::size_t overdueTasks = 0;
    std::size_t upcomingTasks = 0;

    double completionPercentage = 0.0;
    double unfinishedPercentage = 0.0;
};

// Task breakdown for an individual team member.
struct UserStatistics {
    int userId = 0;
    std::string userName;
    std::string userRole;
    std::size_t totalAssigned = 0;
    std::size_t pendingTasks = 0;     // To Do
    std::size_t inProgressTasks = 0;
    std::size_t completedTasks = 0;
    std::size_t unfinishedTasks = 0;  // Pending + In Progress
    std::size_t highPriorityTasks = 0;
    std::size_t overdueTasks = 0;
    double completionPercentage = 0.0;
};

// Breakdown of tasks created on a given date (reuses Task::createdAt).
struct CreationDateStatistics {
    std::string date;  // YYYY-MM-DD, or "(unknown)" when empty
    std::size_t createdTasks = 0;
    std::size_t completedTasks = 0;
    std::size_t unfinishedTasks = 0;
    double completionPercentage = 0.0;
};

// Pure calculation functions (easy to reuse and unit test).
ProjectStatistics calculateProjectStatistics(const UserManager& users,
                                             const TaskManager& tasks,
                                             const PriorityManager& priorities,
                                             const std::string& referenceDate = "",
                                             int upcomingDays = DEFAULT_UPCOMING_DAYS);

std::vector<UserStatistics> calculateUserStatistics(const UserManager& users,
                                                    const TaskManager& tasks,
                                                    const PriorityManager& priorities,
                                                    const std::string& referenceDate = "");

// Returns the user(s) with the highest number of completed tasks.
// Returns an empty vector if there are no users or no completed tasks.
std::vector<UserStatistics> findTopPerformers(const std::vector<UserStatistics>& userStats);

// Groups tasks by Task::createdAt and counts created vs. completed tasks per date.
std::vector<CreationDateStatistics> calculateCreationDateStatistics(const TaskManager& tasks);

// Formatted ASCII progress bar helper (e.g. "[############--------] 60.0%").
std::string formatProgressBar(double percentage, std::size_t width = 20);

// Console report renderers.
void displayProjectSummary(const ProjectStatistics& stats,
                           std::ostream& out = std::cout);

void displayPriorityBreakdown(const ProjectStatistics& stats,
                              std::ostream& out = std::cout);

void displayDeadlineOverview(const TaskManager& tasks,
                             const PriorityManager& priorities,
                             const std::string& referenceDate = "",
                             int upcomingDays = DEFAULT_UPCOMING_DAYS,
                             std::ostream& out = std::cout);

void displayUserStatistics(const std::vector<UserStatistics>& userStats,
                           std::ostream& out = std::cout);

void displayCreationDateReport(const std::vector<CreationDateStatistics>& creationStats,
                               std::ostream& out = std::cout);

void displayFullReport(const UserManager& users,
                       const TaskManager& tasks,
                       const PriorityManager& priorities,
                       const std::string& referenceDate = "",
                       int upcomingDays = DEFAULT_UPCOMING_DAYS,
                       std::ostream& out = std::cout);

// Export the formatted full project report to a text file.
bool exportReportToFile(const UserManager& users,
                        const TaskManager& tasks,
                        const PriorityManager& priorities,
                        const std::string& filePath = DEFAULT_REPORT_FILE,
                        const std::string& referenceDate = "",
                        int upcomingDays = DEFAULT_UPCOMING_DAYS,
                        std::string* errorMessage = nullptr);

// Interactive console menu for Reports and Statistics.
void runReportsMenu(const UserManager& users,
                    const TaskManager& tasks,
                    const PriorityManager& priorities,
                    const std::string& reportFilePath = DEFAULT_REPORT_FILE,
                    std::istream& in = std::cin,
                    std::ostream& out = std::cout);

}  // namespace grupi10

#endif  // REPORTS_H
