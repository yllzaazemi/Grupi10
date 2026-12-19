#include "priorities.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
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

void setError(std::string* errorMessage, const std::string& message) {
    if (errorMessage != nullptr) {
        *errorMessage = message;
    }
}

std::string trimCopy(const std::string& text) {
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

std::string toLowerCopy(const std::string& text) {
    std::string lowered = text;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return lowered;
}

bool parseStrictInt(const std::string& raw, int& outValue) {
    const std::string text = trimCopy(raw);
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

bool parseDateComponents(const std::string& date, int& year, int& month, int& day) {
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

    if (!parseStrictInt(date.substr(0, 4), year) ||
        !parseStrictInt(date.substr(5, 2), month) ||
        !parseStrictInt(date.substr(8, 2), day)) {
        return false;
    }

    if (year < 1 || year > 9999 || month < 1 || month > 12 || day < 1) {
        return false;
    }

    static constexpr int kDaysInMonth[12] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
    };
    int maxDay = kDaysInMonth[month - 1];
    if (month == 2 && PriorityManager::isLeapYear(year)) {
        maxDay = 29;
    }

    return day <= maxDay;
}

// Converts a Gregorian calendar date (year, month, day) to a serial day count
// (days since 1970-01-01). Exact across all valid calendar dates with no DST or
// timezone artifacts (Howard Hinnant's civil-to-days algorithm).
std::int64_t daysFromCivil(int year, int month, int day) {
    std::int64_t y = static_cast<std::int64_t>(year) - (month <= 2 ? 1 : 0);
    const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
    const std::int64_t yoe = y - era * 400;
    const std::int64_t m = static_cast<std::int64_t>(month);
    const std::int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const std::int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

std::string resolveReferenceDate(const std::string& referenceDate) {
    const std::string trimmed = trimCopy(referenceDate);
    if (trimmed.empty()) {
        return PriorityManager::getCurrentDate();
    }
    return trimmed;
}

bool validateTaskReference(int taskId,
                           const TaskValidator& taskValidator,
                           std::string* errorMessage) {
    if (!PriorityManager::isValidTaskId(taskId)) {
        setError(errorMessage, "Task ID must be a positive integer.");
        return false;
    }
    if (taskValidator && !taskValidator(taskId)) {
        setError(errorMessage, "Task ID #" + std::to_string(taskId) + " does not exist.");
        return false;
    }
    return true;
}

std::string formatDeadlineStatus(const TaskPriorityInfo& record,
                                 const std::string& effectiveRefDate,
                                 const TaskCompletedPredicate& isTaskCompleted) {
    if (record.deadline.empty()) {
        return "No Deadline";
    }
    if (isTaskCompleted && isTaskCompleted(record.taskId)) {
        return "Completed";
    }

    int daysLeft = 0;
    if (!PriorityManager::calculateDaysBetween(effectiveRefDate, record.deadline, daysLeft)) {
        return "Unknown";
    }
    if (daysLeft < 0) {
        return "OVERDUE (" + std::to_string(-daysLeft) + "d ago)";
    }
    if (daysLeft == 0) {
        return "Due Today";
    }
    if (daysLeft <= DEFAULT_UPCOMING_DAYS) {
        return "Upcoming (" + std::to_string(daysLeft) + "d left)";
    }
    return "On Track (" + std::to_string(daysLeft) + "d left)";
}

std::vector<int> extractTaskIds(const std::vector<TaskPriorityInfo>& records) {
    std::vector<int> ids;
    ids.reserve(records.size());
    for (const auto& record : records) {
        ids.push_back(record.taskId);
    }
    return ids;
}

std::vector<std::string> splitPipeLine(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    while (true) {
        const std::size_t pos = line.find('|', start);
        if (pos == std::string::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    return fields;
}

bool readLineSafe(std::istream& in, std::string& line) {
    return static_cast<bool>(std::getline(in, line));
}

bool promptInt(std::istream& in,
               std::ostream& out,
               const std::string& prompt,
               int& outValue) {
    out << prompt;
    std::string raw;
    if (!readLineSafe(in, raw)) {
        return false;
    }
    if (!parseStrictInt(raw, outValue)) {
        out << "Error: Please enter a valid integer.\n";
        return false;
    }
    return true;
}

}  // namespace

std::string priorityToString(Priority priority) {
    switch (priority) {
        case Priority::Low:
            return "Low";
        case Priority::Medium:
            return "Medium";
        case Priority::High:
            return "High";
    }
    return "Unknown";
}

bool stringToPriority(const std::string& text, Priority& outPriority) {
    const std::string normalized = toLowerCopy(trimCopy(text));
    if (normalized == "1" || normalized == "low" || normalized == "l") {
        outPriority = Priority::Low;
        return true;
    }
    if (normalized == "2" || normalized == "medium" || normalized == "med" || normalized == "m") {
        outPriority = Priority::Medium;
        return true;
    }
    if (normalized == "3" || normalized == "high" || normalized == "h") {
        outPriority = Priority::High;
        return true;
    }
    return false;
}

bool isValidPriority(Priority priority) {
    return priority == Priority::Low ||
           priority == Priority::Medium ||
           priority == Priority::High;
}

bool PriorityManager::isValidTaskId(int taskId) {
    return taskId > 0;
}

bool PriorityManager::isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

bool PriorityManager::isValidDeadlineDate(const std::string& date, bool allowEmpty) {
    const std::string trimmed = trimCopy(date);
    if (trimmed.empty()) {
        return allowEmpty;
    }
    int year = 0;
    int month = 0;
    int day = 0;
    return parseDateComponents(trimmed, year, month, day);
}

std::string PriorityManager::getCurrentDate() {
    const std::time_t now = std::time(nullptr);
    std::tm localTime{};
#if defined(_WIN32)
    localtime_s(&localTime, &now);
#else
    localtime_r(&now, &localTime);
#endif
    std::ostringstream oss;
    oss << std::setfill('0')
        << std::setw(4) << (localTime.tm_year + 1900) << '-'
        << std::setw(2) << (localTime.tm_mon + 1) << '-'
        << std::setw(2) << localTime.tm_mday;
    return oss.str();
}

bool PriorityManager::calculateDaysBetween(const std::string& fromDate,
                                           const std::string& toDate,
                                           int& outDays) {
    int y1 = 0, m1 = 0, d1 = 0;
    int y2 = 0, m2 = 0, d2 = 0;
    const std::string fromTrimmed = trimCopy(fromDate);
    const std::string toTrimmed = trimCopy(toDate);

    if (!parseDateComponents(fromTrimmed, y1, m1, d1) ||
        !parseDateComponents(toTrimmed, y2, m2, d2)) {
        return false;
    }

    const std::int64_t diff = daysFromCivil(y2, m2, d2) - daysFromCivil(y1, m1, d1);
    if (diff < std::numeric_limits<int>::min() || diff > std::numeric_limits<int>::max()) {
        return false;
    }

    outDays = static_cast<int>(diff);
    return true;
}

int PriorityManager::priorityRank(Priority priority) {
    switch (priority) {
        case Priority::Low:
            return 1;
        case Priority::Medium:
            return 2;
        case Priority::High:
            return 3;
    }
    return 0;
}

int PriorityManager::findIndexByTaskId(int taskId) const {
    for (std::size_t i = 0; i < records_.size(); ++i) {
        if (records_[i].taskId == taskId) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool PriorityManager::hasRecord(int taskId) const {
    return findIndexByTaskId(taskId) >= 0;
}

std::size_t PriorityManager::getRecordCount() const {
    return records_.size();
}

bool PriorityManager::isEmpty() const {
    return records_.empty();
}

const std::vector<TaskPriorityInfo>& PriorityManager::getAllRecords() const {
    return records_;
}

const TaskPriorityInfo* PriorityManager::findByTaskId(int taskId) const {
    const int idx = findIndexByTaskId(taskId);
    if (idx < 0) {
        return nullptr;
    }
    return &records_[static_cast<std::size_t>(idx)];
}

TaskPriorityInfo* PriorityManager::findByTaskId(int taskId) {
    const int idx = findIndexByTaskId(taskId);
    if (idx < 0) {
        return nullptr;
    }
    return &records_[static_cast<std::size_t>(idx)];
}

bool PriorityManager::getPriority(int taskId, Priority& outPriority) const {
    const TaskPriorityInfo* record = findByTaskId(taskId);
    if (record == nullptr) {
        return false;
    }
    outPriority = record->priority;
    return true;
}

bool PriorityManager::getDeadline(int taskId, std::string& outDeadline) const {
    const TaskPriorityInfo* record = findByTaskId(taskId);
    if (record == nullptr) {
        return false;
    }
    outDeadline = record->deadline;
    return true;
}

bool PriorityManager::assignPriority(int taskId,
                                     Priority priority,
                                     const TaskValidator& taskValidator,
                                     std::string* errorMessage) {
    if (!validateTaskReference(taskId, taskValidator, errorMessage)) {
        return false;
    }
    if (!isValidPriority(priority)) {
        setError(errorMessage, "Invalid priority value. Use Low, Medium, or High.");
        return false;
    }

    TaskPriorityInfo* existing = findByTaskId(taskId);
    if (existing != nullptr) {
        existing->priority = priority;
        return true;
    }

    TaskPriorityInfo record;
    record.taskId = taskId;
    record.priority = priority;
    records_.push_back(record);
    return true;
}

bool PriorityManager::assignPriorityFromString(int taskId,
                                               const std::string& priorityText,
                                               const TaskValidator& taskValidator,
                                               std::string* errorMessage) {
    Priority parsed = Priority::Medium;
    if (!stringToPriority(priorityText, parsed)) {
        setError(errorMessage,
                 "Invalid priority selection. Choose 1 (Low), 2 (Medium), or 3 (High).");
        return false;
    }
    return assignPriority(taskId, parsed, taskValidator, errorMessage);
}

bool PriorityManager::updatePriority(int taskId,
                                     Priority newPriority,
                                     std::string* errorMessage) {
    if (!isValidTaskId(taskId)) {
        setError(errorMessage, "Task ID must be a positive integer.");
        return false;
    }
    if (!isValidPriority(newPriority)) {
        setError(errorMessage, "Invalid priority value. Use Low, Medium, or High.");
        return false;
    }

    TaskPriorityInfo* existing = findByTaskId(taskId);
    if (existing == nullptr) {
        setError(errorMessage,
                 "No priority/deadline record found for task ID #" + std::to_string(taskId) + ".");
        return false;
    }

    existing->priority = newPriority;
    return true;
}

bool PriorityManager::updatePriorityFromString(int taskId,
                                               const std::string& priorityText,
                                               std::string* errorMessage) {
    Priority parsed = Priority::Medium;
    if (!stringToPriority(priorityText, parsed)) {
        setError(errorMessage,
                 "Invalid priority selection. Choose 1 (Low), 2 (Medium), or 3 (High).");
        return false;
    }
    return updatePriority(taskId, parsed, errorMessage);
}

bool PriorityManager::assignDeadline(int taskId,
                                     const std::string& deadline,
                                     const TaskValidator& taskValidator,
                                     std::string* errorMessage) {
    if (!validateTaskReference(taskId, taskValidator, errorMessage)) {
        return false;
    }

    const std::string trimmedDate = trimCopy(deadline);
    if (!isValidDeadlineDate(trimmedDate, false)) {
        setError(errorMessage,
                 "Invalid deadline date. Please enter a valid calendar date in YYYY-MM-DD format.");
        return false;
    }

    TaskPriorityInfo* existing = findByTaskId(taskId);
    if (existing != nullptr) {
        existing->deadline = trimmedDate;
        return true;
    }

    TaskPriorityInfo record;
    record.taskId = taskId;
    record.priority = Priority::Medium;
    record.deadline = trimmedDate;
    records_.push_back(record);
    return true;
}

bool PriorityManager::updateDeadline(int taskId,
                                     const std::string& newDeadline,
                                     std::string* errorMessage) {
    if (!isValidTaskId(taskId)) {
        setError(errorMessage, "Task ID must be a positive integer.");
        return false;
    }

    TaskPriorityInfo* existing = findByTaskId(taskId);
    if (existing == nullptr) {
        setError(errorMessage,
                 "No priority/deadline record found for task ID #" + std::to_string(taskId) + ".");
        return false;
    }

    const std::string trimmedDate = trimCopy(newDeadline);
    if (!isValidDeadlineDate(trimmedDate, false)) {
        setError(errorMessage,
                 "Invalid deadline date. Please enter a valid calendar date in YYYY-MM-DD format.");
        return false;
    }

    existing->deadline = trimmedDate;
    return true;
}

bool PriorityManager::clearDeadline(int taskId, std::string* errorMessage) {
    if (!isValidTaskId(taskId)) {
        setError(errorMessage, "Task ID must be a positive integer.");
        return false;
    }

    TaskPriorityInfo* existing = findByTaskId(taskId);
    if (existing == nullptr) {
        setError(errorMessage,
                 "No priority/deadline record found for task ID #" + std::to_string(taskId) + ".");
        return false;
    }

    existing->deadline.clear();
    return true;
}

bool PriorityManager::setTaskPriorityAndDeadline(int taskId,
                                                 Priority priority,
                                                 const std::string& deadline,
                                                 const TaskValidator& taskValidator,
                                                 std::string* errorMessage) {
    if (!validateTaskReference(taskId, taskValidator, errorMessage)) {
        return false;
    }
    if (!isValidPriority(priority)) {
        setError(errorMessage, "Invalid priority value. Use Low, Medium, or High.");
        return false;
    }

    const std::string trimmedDate = trimCopy(deadline);
    if (!isValidDeadlineDate(trimmedDate, true)) {
        setError(errorMessage,
                 "Invalid deadline date. Use YYYY-MM-DD with a valid calendar date, or leave empty.");
        return false;
    }

    TaskPriorityInfo* existing = findByTaskId(taskId);
    if (existing != nullptr) {
        existing->priority = priority;
        existing->deadline = trimmedDate;
        return true;
    }

    TaskPriorityInfo record;
    record.taskId = taskId;
    record.priority = priority;
    record.deadline = trimmedDate;
    records_.push_back(record);
    return true;
}

bool PriorityManager::removeRecord(int taskId, std::string* errorMessage) {
    const int idx = findIndexByTaskId(taskId);
    if (idx < 0) {
        setError(errorMessage,
                 "No priority/deadline record found for task ID #" + std::to_string(taskId) + ".");
        return false;
    }
    records_.erase(records_.begin() + idx);
    return true;
}

bool PriorityManager::getDaysUntilDeadline(int taskId,
                                           int& outDays,
                                           const std::string& referenceDate) const {
    const TaskPriorityInfo* record = findByTaskId(taskId);
    if (record == nullptr || record->deadline.empty()) {
        return false;
    }
    const std::string effectiveRef = resolveReferenceDate(referenceDate);
    return calculateDaysBetween(effectiveRef, record->deadline, outDays);
}

bool PriorityManager::isTaskOverdue(int taskId,
                                    const std::string& referenceDate,
                                    const TaskCompletedPredicate& isTaskCompleted) const {
    if (isTaskCompleted && isTaskCompleted(taskId)) {
        return false;
    }
    int daysLeft = 0;
    if (!getDaysUntilDeadline(taskId, daysLeft, referenceDate)) {
        return false;
    }
    return daysLeft < 0;
}

bool PriorityManager::isTaskUpcoming(int taskId,
                                     int daysAhead,
                                     const std::string& referenceDate,
                                     const TaskCompletedPredicate& isTaskCompleted) const {
    if (daysAhead < 0) {
        return false;
    }
    if (isTaskCompleted && isTaskCompleted(taskId)) {
        return false;
    }
    int daysLeft = 0;
    if (!getDaysUntilDeadline(taskId, daysLeft, referenceDate)) {
        return false;
    }
    return daysLeft >= 0 && daysLeft <= daysAhead;
}

std::vector<TaskPriorityInfo> PriorityManager::getRecordsByPriority(Priority priority) const {
    std::vector<TaskPriorityInfo> filtered;
    for (const auto& record : records_) {
        if (record.priority == priority) {
            filtered.push_back(record);
        }
    }
    return filtered;
}

std::vector<TaskPriorityInfo> PriorityManager::getHighPriorityRecords() const {
    return getRecordsByPriority(Priority::High);
}

std::vector<TaskPriorityInfo> PriorityManager::getOverdueRecords(
    const std::string& referenceDate,
    const TaskCompletedPredicate& isTaskCompleted) const {
    std::vector<TaskPriorityInfo> overdue;
    const std::string effectiveRef = resolveReferenceDate(referenceDate);
    if (!isValidDeadlineDate(effectiveRef, false)) {
        return overdue;
    }

    for (const auto& record : records_) {
        if (isTaskOverdue(record.taskId, effectiveRef, isTaskCompleted)) {
            overdue.push_back(record);
        }
    }

    std::sort(overdue.begin(), overdue.end(),
              [](const TaskPriorityInfo& a, const TaskPriorityInfo& b) {
                  if (a.deadline != b.deadline) {
                      return a.deadline < b.deadline;
                  }
                  const int rankA = PriorityManager::priorityRank(a.priority);
                  const int rankB = PriorityManager::priorityRank(b.priority);
                  if (rankA != rankB) {
                      return rankA > rankB;
                  }
                  return a.taskId < b.taskId;
              });
    return overdue;
}

std::vector<TaskPriorityInfo> PriorityManager::getUpcomingRecords(
    int daysAhead,
    const std::string& referenceDate,
    const TaskCompletedPredicate& isTaskCompleted) const {
    std::vector<TaskPriorityInfo> upcoming;
    if (daysAhead < 0) {
        return upcoming;
    }
    const std::string effectiveRef = resolveReferenceDate(referenceDate);
    if (!isValidDeadlineDate(effectiveRef, false)) {
        return upcoming;
    }

    for (const auto& record : records_) {
        if (isTaskUpcoming(record.taskId, daysAhead, effectiveRef, isTaskCompleted)) {
            upcoming.push_back(record);
        }
    }

    std::sort(upcoming.begin(), upcoming.end(),
              [](const TaskPriorityInfo& a, const TaskPriorityInfo& b) {
                  if (a.deadline != b.deadline) {
                      return a.deadline < b.deadline;
                  }
                  const int rankA = PriorityManager::priorityRank(a.priority);
                  const int rankB = PriorityManager::priorityRank(b.priority);
                  if (rankA != rankB) {
                      return rankA > rankB;
                  }
                  return a.taskId < b.taskId;
              });
    return upcoming;
}

std::vector<TaskPriorityInfo> PriorityManager::getRecordsSortedByPriority(bool highToLow) const {
    std::vector<TaskPriorityInfo> sorted = records_;
    std::sort(sorted.begin(), sorted.end(),
              [highToLow](const TaskPriorityInfo& a, const TaskPriorityInfo& b) {
                  const int rankA = PriorityManager::priorityRank(a.priority);
                  const int rankB = PriorityManager::priorityRank(b.priority);
                  if (rankA != rankB) {
                      return highToLow ? (rankA > rankB) : (rankA < rankB);
                  }
                  const bool hasDateA = !a.deadline.empty();
                  const bool hasDateB = !b.deadline.empty();
                  if (hasDateA != hasDateB) {
                      return hasDateA;
                  }
                  if (hasDateA && a.deadline != b.deadline) {
                      return a.deadline < b.deadline;
                  }
                  return a.taskId < b.taskId;
              });
    return sorted;
}

std::vector<TaskPriorityInfo> PriorityManager::getRecordsSortedByDeadline(bool ascending) const {
    std::vector<TaskPriorityInfo> sorted = records_;
    std::sort(sorted.begin(), sorted.end(),
              [ascending](const TaskPriorityInfo& a, const TaskPriorityInfo& b) {
                  const bool hasDateA = !a.deadline.empty();
                  const bool hasDateB = !b.deadline.empty();
                  if (hasDateA != hasDateB) {
                      return hasDateA;  // Tasks with deadlines always appear before undated ones.
                  }
                  if (hasDateA && a.deadline != b.deadline) {
                      return ascending ? (a.deadline < b.deadline) : (a.deadline > b.deadline);
                  }
                  const int rankA = PriorityManager::priorityRank(a.priority);
                  const int rankB = PriorityManager::priorityRank(b.priority);
                  if (rankA != rankB) {
                      return rankA > rankB;
                  }
                  return a.taskId < b.taskId;
              });
    return sorted;
}

std::vector<int> PriorityManager::getTaskIdsByPriority(Priority priority) const {
    return extractTaskIds(getRecordsByPriority(priority));
}

std::vector<int> PriorityManager::getOverdueTaskIds(
    const std::string& referenceDate,
    const TaskCompletedPredicate& isTaskCompleted) const {
    return extractTaskIds(getOverdueRecords(referenceDate, isTaskCompleted));
}

std::vector<int> PriorityManager::getUpcomingTaskIds(
    int daysAhead,
    const std::string& referenceDate,
    const TaskCompletedPredicate& isTaskCompleted) const {
    return extractTaskIds(getUpcomingRecords(daysAhead, referenceDate, isTaskCompleted));
}

std::vector<int> PriorityManager::getTaskIdsSortedByPriority(bool highToLow) const {
    return extractTaskIds(getRecordsSortedByPriority(highToLow));
}

std::vector<int> PriorityManager::getTaskIdsSortedByDeadline(bool ascending) const {
    return extractTaskIds(getRecordsSortedByDeadline(ascending));
}

void PriorityManager::displayRecordDetails(const TaskPriorityInfo& record,
                                           const std::string& referenceDate,
                                           const TaskCompletedPredicate& isTaskCompleted,
                                           std::ostream& out) const {
    const std::string effectiveRef = resolveReferenceDate(referenceDate);
    out << "Task ID  : #" << record.taskId << '\n'
        << "Priority : " << priorityToString(record.priority) << '\n'
        << "Deadline : " << (record.deadline.empty() ? "Not set" : record.deadline) << '\n'
        << "Status   : " << formatDeadlineStatus(record, effectiveRef, isTaskCompleted) << '\n';
}

void PriorityManager::displayRecords(const std::vector<TaskPriorityInfo>& records,
                                     const std::string& heading,
                                     const std::string& referenceDate,
                                     const TaskCompletedPredicate& isTaskCompleted,
                                     std::ostream& out) const {
    out << "\n=== " << heading << " ===\n";
    if (records.empty()) {
        out << "No tasks found.\n";
        return;
    }

    const std::string effectiveRef = resolveReferenceDate(referenceDate);
    out << std::left
        << std::setw(10) << "Task ID"
        << std::setw(12) << "Priority"
        << std::setw(14) << "Deadline"
        << "Status" << '\n'
        << std::string(58, '-') << '\n';

    for (const auto& record : records) {
        out << std::left
            << std::setw(10) << ("#" + std::to_string(record.taskId))
            << std::setw(12) << priorityToString(record.priority)
            << std::setw(14) << (record.deadline.empty() ? "Not set" : record.deadline)
            << formatDeadlineStatus(record, effectiveRef, isTaskCompleted) << '\n';
    }
}

void PriorityManager::displayAllRecords(const std::string& referenceDate,
                                        const TaskCompletedPredicate& isTaskCompleted,
                                        std::ostream& out) const {
    displayRecords(records_, "All Task Priorities & Deadlines",
                   referenceDate, isTaskCompleted, out);
}

void PriorityManager::displayHighPriorityTasks(std::ostream& out) const {
    displayRecords(getHighPriorityRecords(), "High-Priority Tasks", "", nullptr, out);
}

void PriorityManager::displayTasksByPriority(Priority priority, std::ostream& out) const {
    displayRecords(getRecordsByPriority(priority),
                   priorityToString(priority) + "-Priority Tasks", "", nullptr, out);
}

void PriorityManager::displayOverdueTasks(const std::string& referenceDate,
                                          const TaskCompletedPredicate& isTaskCompleted,
                                          std::ostream& out) const {
    displayRecords(getOverdueRecords(referenceDate, isTaskCompleted),
                   "Overdue Tasks", referenceDate, isTaskCompleted, out);
}

void PriorityManager::displayUpcomingDeadlines(int daysAhead,
                                               const std::string& referenceDate,
                                               const TaskCompletedPredicate& isTaskCompleted,
                                               std::ostream& out) const {
    displayRecords(getUpcomingRecords(daysAhead, referenceDate, isTaskCompleted),
                   "Upcoming Deadlines (Next " + std::to_string(daysAhead) + " Days)",
                   referenceDate, isTaskCompleted, out);
}

bool PriorityManager::saveToFile(const std::string& filePath,
                                 std::string* errorMessage) const {
    try {
        const std::filesystem::path targetPath(filePath);
        if (targetPath.has_parent_path()) {
            std::filesystem::create_directories(targetPath.parent_path());
        }
    } catch (const std::filesystem::filesystem_error& ex) {
        setError(errorMessage, std::string("Failed to create data directory: ") + ex.what());
        return false;
    }

    std::ofstream outFile(filePath, std::ios::trunc);
    if (!outFile.is_open()) {
        setError(errorMessage, "Could not open file for writing: " + filePath);
        return false;
    }

    outFile << "# taskId|priority|deadline\n";
    for (const auto& record : records_) {
        outFile << record.taskId << '|'
                << priorityToString(record.priority) << '|'
                << record.deadline << '\n';
    }

    if (!outFile.good()) {
        setError(errorMessage, "Failed while writing priority data to: " + filePath);
        return false;
    }
    return true;
}

bool PriorityManager::loadFromFile(const std::string& filePath,
                                   std::string* errorMessage) {
    std::ifstream inFile(filePath);
    if (!inFile.is_open()) {
        setError(errorMessage, "Could not open file for reading: " + filePath);
        return false;
    }

    std::vector<TaskPriorityInfo> loaded;
    std::unordered_set<int> seenIds;
    std::string line;
    std::size_t lineNumber = 0;

    while (std::getline(inFile, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::string trimmed = trimCopy(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }

        const std::vector<std::string> fields = splitPipeLine(line);
        if (fields.size() != 3) {
            setError(errorMessage,
                     "Malformed record on line " + std::to_string(lineNumber) + " in " + filePath + ".");
            return false;
        }

        int taskId = 0;
        if (!parseStrictInt(fields[0], taskId) || !isValidTaskId(taskId)) {
            setError(errorMessage,
                     "Invalid task ID on line " + std::to_string(lineNumber) + " in " + filePath + ".");
            return false;
        }
        if (seenIds.count(taskId) > 0) {
            setError(errorMessage,
                     "Duplicate task ID #" + std::to_string(taskId) +
                     " on line " + std::to_string(lineNumber) + ".");
            return false;
        }

        Priority priority = Priority::Medium;
        if (!stringToPriority(fields[1], priority)) {
            setError(errorMessage,
                     "Invalid priority on line " + std::to_string(lineNumber) + " in " + filePath + ".");
            return false;
        }

        const std::string deadline = trimCopy(fields[2]);
        if (!isValidDeadlineDate(deadline, true)) {
            setError(errorMessage,
                     "Invalid deadline date on line " + std::to_string(lineNumber) + " in " + filePath + ".");
            return false;
        }

        TaskPriorityInfo record;
        record.taskId = taskId;
        record.priority = priority;
        record.deadline = deadline;
        loaded.push_back(record);
        seenIds.insert(taskId);
    }

    records_ = std::move(loaded);
    return true;
}

void runPriorityDeadlineMenu(PriorityManager& manager,
                             const TaskValidator& taskValidator,
                             const TaskCompletedPredicate& isTaskCompleted,
                             const std::string& dataFilePath,
                             std::istream& in,
                             std::ostream& out) {
    while (true) {
        out << "\n===== Priorities and Deadlines =====\n"
            << "1. Assign priority to a task\n"
            << "2. Update task priority\n"
            << "3. Assign deadline to a task (YYYY-MM-DD)\n"
            << "4. Update task deadline (YYYY-MM-DD)\n"
            << "5. Display all priorities and deadlines\n"
            << "6. Display tasks sorted by priority (High to Low)\n"
            << "7. Display tasks sorted by deadline (Earliest first)\n"
            << "8. Filter tasks by priority (Low/Medium/High)\n"
            << "9. Display High-priority tasks\n"
            << "10. Display overdue tasks\n"
            << "11. Display upcoming deadlines\n"
            << "12. Save priorities and deadlines to file\n"
            << "0. Back to main menu\n"
            << "Select an option: ";

        std::string choiceLine;
        if (!readLineSafe(in, choiceLine)) {
            return;
        }

        int choice = -1;
        if (!parseStrictInt(choiceLine, choice)) {
            out << "Invalid choice. Please enter a number between 0 and 12.\n";
            continue;
        }

        switch (choice) {
            case 0:
                return;

            case 1: {
                int taskId = 0;
                if (!promptInt(in, out, "Enter task ID: ", taskId)) {
                    break;
                }
                out << "Enter priority [1=Low, 2=Medium, 3=High]: ";
                std::string priorityLine;
                if (!readLineSafe(in, priorityLine)) return;

                std::string error;
                if (manager.assignPriorityFromString(taskId, priorityLine, taskValidator, &error)) {
                    out << "Priority assigned to task #" << taskId << ".\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }

            case 2: {
                int taskId = 0;
                if (!promptInt(in, out, "Enter task ID to update priority: ", taskId)) {
                    break;
                }
                out << "Enter new priority [1=Low, 2=Medium, 3=High]: ";
                std::string priorityLine;
                if (!readLineSafe(in, priorityLine)) return;

                std::string error;
                if (manager.updatePriorityFromString(taskId, priorityLine, &error)) {
                    out << "Priority updated for task #" << taskId << ".\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }

            case 3: {
                int taskId = 0;
                if (!promptInt(in, out, "Enter task ID: ", taskId)) {
                    break;
                }
                out << "Enter deadline (YYYY-MM-DD): ";
                std::string dateLine;
                if (!readLineSafe(in, dateLine)) return;

                std::string error;
                if (manager.assignDeadline(taskId, dateLine, taskValidator, &error)) {
                    out << "Deadline assigned to task #" << taskId << ".\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }

            case 4: {
                int taskId = 0;
                if (!promptInt(in, out, "Enter task ID to update deadline: ", taskId)) {
                    break;
                }
                out << "Enter new deadline (YYYY-MM-DD): ";
                std::string dateLine;
                if (!readLineSafe(in, dateLine)) return;

                std::string error;
                if (manager.updateDeadline(taskId, dateLine, &error)) {
                    out << "Deadline updated for task #" << taskId << ".\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }

            case 5:
                manager.displayAllRecords("", isTaskCompleted, out);
                break;

            case 6:
                manager.displayRecords(manager.getRecordsSortedByPriority(true),
                                       "Tasks Sorted by Priority (High to Low)",
                                       "", isTaskCompleted, out);
                break;

            case 7:
                manager.displayRecords(manager.getRecordsSortedByDeadline(true),
                                       "Tasks Sorted by Deadline (Earliest First)",
                                       "", isTaskCompleted, out);
                break;

            case 8: {
                out << "Filter by priority [1=Low, 2=Medium, 3=High]: ";
                std::string priorityLine;
                if (!readLineSafe(in, priorityLine)) return;

                Priority selected = Priority::Medium;
                if (!stringToPriority(priorityLine, selected)) {
                    out << "Error: Invalid priority selection. Choose 1 (Low), 2 (Medium), or 3 (High).\n";
                    break;
                }
                manager.displayTasksByPriority(selected, out);
                break;
            }

            case 9:
                manager.displayHighPriorityTasks(out);
                break;

            case 10:
                manager.displayOverdueTasks("", isTaskCompleted, out);
                break;

            case 11: {
                out << "Show deadlines within how many days (default "
                    << DEFAULT_UPCOMING_DAYS << "): ";
                std::string daysLine;
                if (!readLineSafe(in, daysLine)) return;

                int daysAhead = DEFAULT_UPCOMING_DAYS;
                if (!trimCopy(daysLine).empty()) {
                    if (!parseStrictInt(daysLine, daysAhead) || daysAhead < 0) {
                        out << "Error: Please enter a non-negative number of days.\n";
                        break;
                    }
                }
                manager.displayUpcomingDeadlines(daysAhead, "", isTaskCompleted, out);
                break;
            }

            case 12: {
                std::string error;
                if (manager.saveToFile(dataFilePath, &error)) {
                    out << "Priorities and deadlines saved to " << dataFilePath << ".\n";
                } else {
                    out << "Error: " << error << '\n';
                }
                break;
            }

            default:
                out << "Invalid choice. Please enter a number between 0 and 12.\n";
                break;
        }
    }
}

}  // namespace grupi10
