#ifndef PRIORITIES_H
#define PRIORITIES_H

#include <cstddef>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace grupi10 {

// Represents the priority level of a task.
// Shared with Task Management (Person 2) and Reports/Statistics (Person 4).
enum class Priority {
    Low,
    Medium,
    High
};

// Priority and deadline metadata linked to an existing Task by Task::id.
// Integration notes:
// - Does NOT define a duplicate Task struct.
// - Person 2 (Task Management): taskId maps directly to Task::id (> 0).
//   Pass `[&taskManager](int id) { return taskManager.taskExists(id); }`
//   as the TaskValidator callback when assigning priorities or deadlines.
//   When checking overdue/upcoming tasks, pass an optional predicate such as:
//   `[&taskManager](int id) {
//        const Task* t = taskManager.findTaskById(id);
//        return t != nullptr && t->status == TaskStatus::Completed;
//    }`
// - Person 4 (Reports & Statistics): can query records via PriorityManager
//   getters (overdue, upcoming, filtered by priority, sorted).
struct TaskPriorityInfo {
    int taskId = 0;
    Priority priority = Priority::Medium;
    std::string deadline;  // Format: YYYY-MM-DD (empty if no deadline is set)
};

// Optional callback supplied by Person 2 (Task Management) to verify that a
// positive task ID exists before assigning a priority or deadline.
using TaskValidator = std::function<bool(int)>;

// Optional callback to exclude completed tasks from overdue/upcoming results.
using TaskCompletedPredicate = std::function<bool(int)>;

// Default file path and upcoming deadline window (in days).
constexpr const char* DEFAULT_PRIORITIES_FILE = "data/priorities.txt";
constexpr int DEFAULT_UPCOMING_DAYS = 7;

// Priority conversion and validation helpers.
std::string priorityToString(Priority priority);
bool stringToPriority(const std::string& text, Priority& outPriority);
bool isValidPriority(Priority priority);

// Manages task priorities, deadlines, calendar date validation, overdue and
// upcoming deadline detection, sorting, filtering, display, and persistence.
class PriorityManager {
public:
    PriorityManager() = default;

    // Lookup and accessors.
    bool hasRecord(int taskId) const;
    std::size_t getRecordCount() const;
    bool isEmpty() const;
    const std::vector<TaskPriorityInfo>& getAllRecords() const;
    const TaskPriorityInfo* findByTaskId(int taskId) const;
    TaskPriorityInfo* findByTaskId(int taskId);
    bool getPriority(int taskId, Priority& outPriority) const;
    bool getDeadline(int taskId, std::string& outDeadline) const;

    // Priority assignment and updates.
    // assign* creates a record if missing, or updates the existing record.
    // update* requires an existing record for taskId.
    bool assignPriority(int taskId,
                        Priority priority,
                        const TaskValidator& taskValidator = nullptr,
                        std::string* errorMessage = nullptr);
    bool assignPriorityFromString(int taskId,
                                  const std::string& priorityText,
                                  const TaskValidator& taskValidator = nullptr,
                                  std::string* errorMessage = nullptr);
    bool updatePriority(int taskId,
                        Priority newPriority,
                        std::string* errorMessage = nullptr);
    bool updatePriorityFromString(int taskId,
                                  const std::string& priorityText,
                                  std::string* errorMessage = nullptr);

    // Deadline assignment and updates (format: YYYY-MM-DD).
    // assignDeadline creates a record if missing (with default Medium priority)
    // or updates the existing record's deadline.
    // updateDeadline requires an existing record for taskId.
    bool assignDeadline(int taskId,
                        const std::string& deadline,
                        const TaskValidator& taskValidator = nullptr,
                        std::string* errorMessage = nullptr);
    bool updateDeadline(int taskId,
                        const std::string& newDeadline,
                        std::string* errorMessage = nullptr);
    bool clearDeadline(int taskId, std::string* errorMessage = nullptr);

    // Combined assignment and deletion (call removeRecord when a task is deleted).
    bool setTaskPriorityAndDeadline(int taskId,
                                    Priority priority,
                                    const std::string& deadline,
                                    const TaskValidator& taskValidator = nullptr,
                                    std::string* errorMessage = nullptr);
    bool removeRecord(int taskId, std::string* errorMessage = nullptr);

    // Overdue and upcoming deadline identification.
    // If referenceDate is empty, today's local date (YYYY-MM-DD) is used.
    bool getDaysUntilDeadline(int taskId,
                              int& outDays,
                              const std::string& referenceDate = "") const;
    bool isTaskOverdue(int taskId,
                       const std::string& referenceDate = "",
                       const TaskCompletedPredicate& isTaskCompleted = nullptr) const;
    bool isTaskUpcoming(int taskId,
                        int daysAhead = DEFAULT_UPCOMING_DAYS,
                        const std::string& referenceDate = "",
                        const TaskCompletedPredicate& isTaskCompleted = nullptr) const;

    // Filtering.
    std::vector<TaskPriorityInfo> getRecordsByPriority(Priority priority) const;
    std::vector<TaskPriorityInfo> getHighPriorityRecords() const;
    std::vector<TaskPriorityInfo> getOverdueRecords(
        const std::string& referenceDate = "",
        const TaskCompletedPredicate& isTaskCompleted = nullptr) const;
    std::vector<TaskPriorityInfo> getUpcomingRecords(
        int daysAhead = DEFAULT_UPCOMING_DAYS,
        const std::string& referenceDate = "",
        const TaskCompletedPredicate& isTaskCompleted = nullptr) const;

    // Sorting.
    std::vector<TaskPriorityInfo> getRecordsSortedByPriority(bool highToLow = true) const;
    std::vector<TaskPriorityInfo> getRecordsSortedByDeadline(bool ascending = true) const;

    // Task ID convenience queries for easy integration with TaskManager/Reports.
    std::vector<int> getTaskIdsByPriority(Priority priority) const;
    std::vector<int> getOverdueTaskIds(
        const std::string& referenceDate = "",
        const TaskCompletedPredicate& isTaskCompleted = nullptr) const;
    std::vector<int> getUpcomingTaskIds(
        int daysAhead = DEFAULT_UPCOMING_DAYS,
        const std::string& referenceDate = "",
        const TaskCompletedPredicate& isTaskCompleted = nullptr) const;
    std::vector<int> getTaskIdsSortedByPriority(bool highToLow = true) const;
    std::vector<int> getTaskIdsSortedByDeadline(bool ascending = true) const;

    // Console display helpers.
    void displayRecordDetails(const TaskPriorityInfo& record,
                              const std::string& referenceDate = "",
                              const TaskCompletedPredicate& isTaskCompleted = nullptr,
                              std::ostream& out = std::cout) const;
    void displayRecords(const std::vector<TaskPriorityInfo>& records,
                        const std::string& heading,
                        const std::string& referenceDate = "",
                        const TaskCompletedPredicate& isTaskCompleted = nullptr,
                        std::ostream& out = std::cout) const;
    void displayAllRecords(const std::string& referenceDate = "",
                           const TaskCompletedPredicate& isTaskCompleted = nullptr,
                           std::ostream& out = std::cout) const;
    void displayHighPriorityTasks(std::ostream& out = std::cout) const;
    void displayTasksByPriority(Priority priority, std::ostream& out = std::cout) const;
    void displayOverdueTasks(const std::string& referenceDate = "",
                             const TaskCompletedPredicate& isTaskCompleted = nullptr,
                             std::ostream& out = std::cout) const;
    void displayUpcomingDeadlines(int daysAhead = DEFAULT_UPCOMING_DAYS,
                                  const std::string& referenceDate = "",
                                  const TaskCompletedPredicate& isTaskCompleted = nullptr,
                                  std::ostream& out = std::cout) const;

    // Persistent text-file storage (format: taskId|priority|deadline).
    bool saveToFile(const std::string& filePath = DEFAULT_PRIORITIES_FILE,
                    std::string* errorMessage = nullptr) const;
    bool loadFromFile(const std::string& filePath = DEFAULT_PRIORITIES_FILE,
                      std::string* errorMessage = nullptr);

    // Validation and date helpers (scoped inside PriorityManager to avoid
    // symbol collisions with other Group 10 modules).
    static bool isValidTaskId(int taskId);
    static bool isLeapYear(int year);
    static bool isValidDeadlineDate(const std::string& date, bool allowEmpty = true);
    static std::string getCurrentDate();
    static bool calculateDaysBetween(const std::string& fromDate,
                                     const std::string& toDate,
                                     int& outDays);
    static int priorityRank(Priority priority);

private:
    std::vector<TaskPriorityInfo> records_;

    int findIndexByTaskId(int taskId) const;
};

// Interactive console menu for Priorities and Deadlines.
// Accepts custom streams for testing and easy integration into main.cpp.
void runPriorityDeadlineMenu(PriorityManager& manager,
                             const TaskValidator& taskValidator = nullptr,
                             const TaskCompletedPredicate& isTaskCompleted = nullptr,
                             const std::string& dataFilePath = DEFAULT_PRIORITIES_FILE,
                             std::istream& in = std::cin,
                             std::ostream& out = std::cout);

}  // namespace grupi10

#endif  // PRIORITIES_H
