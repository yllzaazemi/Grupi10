#include "users.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace grupi10 {

namespace {

constexpr char FIELD_DELIMITER = '|';
constexpr const char* FILE_HEADER = "# id|name|email|role";

void setError(std::string* errorMessage, const std::string& message) {
    if (errorMessage != nullptr) {
        *errorMessage = message;
    }
}

bool hasForbiddenChars(const std::string& text) {
    return text.find(FIELD_DELIMITER) != std::string::npos ||
           text.find('\n') != std::string::npos ||
           text.find('\r') != std::string::npos;
}

std::string toLowerCopy(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return text;
}

bool parseStrictInt(const std::string& raw, int& outValue) {
    std::string text = UserManager::trim(raw);
    if (text.empty()) {
        return false;
    }

    std::size_t start = (text[0] == '-' || text[0] == '+') ? 1 : 0;
    if (start == text.size()) {
        return false;
    }
    for (std::size_t i = start; i < text.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(text[i]))) {
            return false;
        }
    }

    try {
        long long value = std::stoll(text);
        if (value < std::numeric_limits<int>::min() ||
            value > std::numeric_limits<int>::max()) {
            return false;
        }
        outValue = static_cast<int>(value);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool readLine(std::istream& in, std::ostream& out, const std::string& prompt, std::string& line) {
    out << prompt;
    return static_cast<bool>(std::getline(in, line));
}

bool readInt(std::istream& in, std::ostream& out, const std::string& prompt, int& outValue) {
    std::string line;
    while (true) {
        if (!readLine(in, out, prompt, line)) {
            return false;
        }
        if (parseStrictInt(line, outValue)) {
            return true;
        }
        out << "Invalid number. Please enter a valid integer.\n";
    }
}

bool readConfirmation(std::istream& in, std::ostream& out, const std::string& prompt, bool& confirmed) {
    std::string line;
    while (true) {
        if (!readLine(in, out, prompt, line)) {
            confirmed = false;
            return false;
        }
        std::string answer = toLowerCopy(UserManager::trim(line));
        if (answer == "y" || answer == "yes") {
            confirmed = true;
            return true;
        }
        if (answer == "n" || answer == "no") {
            confirmed = false;
            return true;
        }
        out << "Please enter 'y' (yes) or 'n' (no).\n";
    }
}

bool validateFields(const std::string& name,
                    const std::string& email,
                    const std::string& role,
                    std::string& cleanName,
                    std::string& cleanEmail,
                    std::string& cleanRole,
                    std::string* errorMessage) {
    cleanName = UserManager::trim(name);
    if (!UserManager::isValidName(cleanName)) {
        setError(errorMessage, "Name cannot be empty or contain '|', newlines, or carriage returns.");
        return false;
    }

    cleanEmail = UserManager::trim(email);
    if (!UserManager::isValidEmail(cleanEmail)) {
        setError(errorMessage, "Email must be valid (e.g., name@example.com) with no spaces or '|'.");
        return false;
    }

    cleanRole = UserManager::trim(role);
    if (!UserManager::isValidRole(cleanRole)) {
        setError(errorMessage, "Role cannot be empty or contain '|', newlines, or carriage returns.");
        return false;
    }

    return true;
}

bool deserializeUser(const std::string& line, User& outUser) {
    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string field;
    while (std::getline(ss, field, FIELD_DELIMITER)) {
        parts.push_back(field);
    }
    if (!line.empty() && line.back() == FIELD_DELIMITER) {
        parts.push_back("");
    }
    if (parts.size() != 4) {
        return false;
    }

    int id = 0;
    if (!parseStrictInt(parts[0], id) || !UserManager::isValidUserId(id)) {
        return false;
    }

    std::string name, email, role;
    if (!validateFields(parts[1], parts[2], parts[3], name, email, role, nullptr)) {
        return false;
    }

    outUser = User{id, name, email, role};
    return true;
}

void saveUsers(const UserManager& manager, const std::string& dataFilePath, std::ostream& out) {
    std::string error;
    if (manager.saveToFile(dataFilePath, &error)) {
        out << "Saved changes to '" << dataFilePath << "'.\n";
    } else {
        out << "Warning: " << error << "\n";
    }
}

bool handleAddUser(UserManager& manager, const std::string& dataFilePath,
                   std::istream& in, std::ostream& out) {
    out << "\n--- Add New User ---\n";
    int suggestedId = manager.generateNextId();
    int id = 0;
    if (!readInt(in, out, "Enter User ID (0 to auto-assign " + std::to_string(suggestedId) + "): ", id)) {
        return false;
    }

    if (id == 0) {
        id = suggestedId;
        out << "Assigned ID: " << id << "\n";
    } else if (!UserManager::isValidUserId(id)) {
        out << "Error: User ID must be a positive integer.\n";
        return true;
    } else if (manager.userExists(id)) {
        out << "Error: A user with ID " << id << " already exists.\n";
        return true;
    }

    std::string name, email, role;
    if (!readLine(in, out, "Enter Full Name: ", name) ||
        !readLine(in, out, "Enter Email: ", email) ||
        !readLine(in, out, "Enter Role (e.g., Member, Lead, Admin): ", role)) {
        return false;
    }

    User newUser{id, name, email, role};
    std::string error;
    if (!manager.addUser(newUser, &error)) {
        out << "Error: " << error << "\n";
        return true;
    }

    out << "User added successfully!\n";
    manager.displayUserDetails(*manager.findUserById(id), out);
    saveUsers(manager, dataFilePath, out);
    return true;
}

bool handleSearchUser(const UserManager& manager, std::istream& in, std::ostream& out) {
    out << "\n--- Search User by ID ---\n";
    int id = 0;
    if (!readInt(in, out, "Enter User ID to search: ", id)) {
        return false;
    }
    if (!UserManager::isValidUserId(id)) {
        out << "Error: User ID must be a positive integer.\n";
        return true;
    }

    const User* user = manager.findUserById(id);
    if (user == nullptr) {
        out << "No user found with ID " << id << ".\n";
        return true;
    }

    out << "User found:\n";
    manager.displayUserDetails(*user, out);
    return true;
}

bool handleUpdateUser(UserManager& manager, const std::string& dataFilePath,
                      std::istream& in, std::ostream& out) {
    out << "\n--- Update User ---\n";
    int id = 0;
    if (!readInt(in, out, "Enter User ID to update: ", id)) {
        return false;
    }

    const User* existing = manager.findUserById(id);
    if (existing == nullptr) {
        out << "No user found with ID " << id << ".\n";
        return true;
    }

    out << "Current details:\n";
    manager.displayUserDetails(*existing, out);
    out << "(Press Enter to keep the current value.)\n";

    std::string nameInput, emailInput, roleInput;
    if (!readLine(in, out, "New Name [" + existing->name + "]: ", nameInput) ||
        !readLine(in, out, "New Email [" + existing->email + "]: ", emailInput) ||
        !readLine(in, out, "New Role [" + existing->role + "]: ", roleInput)) {
        return false;
    }

    std::string finalName = UserManager::trim(nameInput).empty() ? existing->name : nameInput;
    std::string finalEmail = UserManager::trim(emailInput).empty() ? existing->email : emailInput;
    std::string finalRole = UserManager::trim(roleInput).empty() ? existing->role : roleInput;

    std::string error;
    if (!manager.updateUser(id, finalName, finalEmail, finalRole, &error)) {
        out << "Error: " << error << "\n";
        return true;
    }

    out << "User updated successfully!\n";
    manager.displayUserDetails(*manager.findUserById(id), out);
    saveUsers(manager, dataFilePath, out);
    return true;
}

bool handleDeleteUser(UserManager& manager, const std::string& dataFilePath,
                      std::istream& in, std::ostream& out) {
    out << "\n--- Delete User ---\n";
    int id = 0;
    if (!readInt(in, out, "Enter User ID to delete: ", id)) {
        return false;
    }

    const User* existing = manager.findUserById(id);
    if (existing == nullptr) {
        out << "No user found with ID " << id << ".\n";
        return true;
    }

    out << "Selected user:\n";
    manager.displayUserDetails(*existing, out);

    bool confirmed = false;
    if (!readConfirmation(in, out, "Are you sure you want to delete this user? (y/n): ", confirmed)) {
        return false;
    }
    if (!confirmed) {
        out << "Deletion cancelled.\n";
        return true;
    }

    std::string error;
    if (!manager.deleteUser(id, &error)) {
        out << "Error: " << error << "\n";
        return true;
    }

    out << "User deleted successfully.\n";
    saveUsers(manager, dataFilePath, out);
    return true;
}

}  // namespace

std::string UserManager::trim(const std::string& text) {
    const std::string ws = " \t\r\n\v\f";
    std::size_t first = text.find_first_not_of(ws);
    if (first == std::string::npos) {
        return "";
    }
    std::size_t last = text.find_last_not_of(ws);
    return text.substr(first, last - first + 1);
}

bool UserManager::isValidUserId(int userId) {
    return userId > 0;
}

bool UserManager::isValidName(const std::string& name) {
    std::string trimmed = trim(name);
    return !trimmed.empty() && !hasForbiddenChars(trimmed);
}

bool UserManager::isValidEmail(const std::string& email) {
    std::string trimmed = trim(email);
    if (trimmed.empty() || hasForbiddenChars(trimmed)) {
        return false;
    }
    for (unsigned char ch : trimmed) {
        if (std::isspace(ch)) {
            return false;
        }
    }

    std::size_t atPos = trimmed.find('@');
    if (atPos == std::string::npos || atPos == 0 ||
        trimmed.find('@', atPos + 1) != std::string::npos) {
        return false;
    }

    std::string domain = trimmed.substr(atPos + 1);
    if (domain.empty() || domain.front() == '.' || domain.back() == '.' ||
        domain.find("..") != std::string::npos) {
        return false;
    }

    std::size_t lastDot = domain.rfind('.');
    if (lastDot == std::string::npos) {
        return false;
    }

    return domain.substr(lastDot + 1).size() >= 2;
}

bool UserManager::isValidRole(const std::string& role) {
    std::string trimmed = trim(role);
    return !trimmed.empty() && !hasForbiddenChars(trimmed);
}

int UserManager::findIndexById(int userId) const {
    for (std::size_t i = 0; i < users_.size(); ++i) {
        if (users_[i].id == userId) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int UserManager::generateNextId() const {
    int maxId = 0;
    for (const User& user : users_) {
        if (user.id > maxId) {
            maxId = user.id;
        }
    }
    return maxId + 1;
}

bool UserManager::userExists(int userId) const {
    return findIndexById(userId) != -1;
}

std::size_t UserManager::getUserCount() const {
    return users_.size();
}

bool UserManager::isEmpty() const {
    return users_.empty();
}

const std::vector<User>& UserManager::getAllUsers() const {
    return users_;
}

const User* UserManager::findUserById(int userId) const {
    int index = findIndexById(userId);
    return index == -1 ? nullptr : &users_[static_cast<std::size_t>(index)];
}

User* UserManager::findUserById(int userId) {
    int index = findIndexById(userId);
    return index == -1 ? nullptr : &users_[static_cast<std::size_t>(index)];
}

bool UserManager::addUser(const User& user, std::string* errorMessage) {
    if (!isValidUserId(user.id)) {
        setError(errorMessage, "User ID must be a positive integer.");
        return false;
    }
    if (userExists(user.id)) {
        setError(errorMessage, "A user with ID " + std::to_string(user.id) + " already exists.");
        return false;
    }

    std::string cleanName, cleanEmail, cleanRole;
    if (!validateFields(user.name, user.email, user.role, cleanName, cleanEmail, cleanRole, errorMessage)) {
        return false;
    }

    users_.push_back(User{user.id, cleanName, cleanEmail, cleanRole});
    return true;
}

bool UserManager::createUser(const std::string& name,
                             const std::string& email,
                             const std::string& role,
                             std::string* errorMessage,
                             int* createdUserId) {
    int newId = generateNextId();
    if (!addUser(User{newId, name, email, role}, errorMessage)) {
        return false;
    }
    if (createdUserId != nullptr) {
        *createdUserId = newId;
    }
    return true;
}

bool UserManager::updateUser(int userId,
                             const std::string& newName,
                             const std::string& newEmail,
                             const std::string& newRole,
                             std::string* errorMessage) {
    if (!isValidUserId(userId)) {
        setError(errorMessage, "User ID must be a positive integer.");
        return false;
    }

    User* target = findUserById(userId);
    if (target == nullptr) {
        setError(errorMessage, "No user found with ID " + std::to_string(userId) + ".");
        return false;
    }

    std::string cleanName, cleanEmail, cleanRole;
    if (!validateFields(newName, newEmail, newRole, cleanName, cleanEmail, cleanRole, errorMessage)) {
        return false;
    }

    target->name = cleanName;
    target->email = cleanEmail;
    target->role = cleanRole;
    return true;
}

bool UserManager::deleteUser(int userId, std::string* errorMessage) {
    if (!isValidUserId(userId)) {
        setError(errorMessage, "User ID must be a positive integer.");
        return false;
    }

    int index = findIndexById(userId);
    if (index == -1) {
        setError(errorMessage, "No user found with ID " + std::to_string(userId) + ".");
        return false;
    }

    users_.erase(users_.begin() + index);
    return true;
}

void UserManager::displayUserDetails(const User& user, std::ostream& out) const {
    out << "  ID    : " << user.id << "\n"
        << "  Name  : " << user.name << "\n"
        << "  Email : " << user.email << "\n"
        << "  Role  : " << user.role << "\n";
}

void UserManager::displayAllUsers(std::ostream& out) const {
    out << "\n--- Registered Users ---\n";
    if (users_.empty()) {
        out << "No users registered yet.\n";
        return;
    }

    std::size_t idWidth = 4;
    std::size_t nameWidth = 10;
    std::size_t emailWidth = 12;
    std::size_t roleWidth = 8;

    for (const User& user : users_) {
        idWidth = std::max(idWidth, std::to_string(user.id).size());
        nameWidth = std::max(nameWidth, user.name.size());
        emailWidth = std::max(emailWidth, user.email.size());
        roleWidth = std::max(roleWidth, user.role.size());
    }

    const std::string divider(idWidth + nameWidth + emailWidth + roleWidth + 9, '-');
    out << divider << "\n"
        << std::left
        << std::setw(static_cast<int>(idWidth)) << "ID" << " | "
        << std::setw(static_cast<int>(nameWidth)) << "Name" << " | "
        << std::setw(static_cast<int>(emailWidth)) << "Email" << " | "
        << std::setw(static_cast<int>(roleWidth)) << "Role" << "\n"
        << divider << "\n";

    for (const User& user : users_) {
        out << std::left
            << std::setw(static_cast<int>(idWidth)) << user.id << " | "
            << std::setw(static_cast<int>(nameWidth)) << user.name << " | "
            << std::setw(static_cast<int>(emailWidth)) << user.email << " | "
            << std::setw(static_cast<int>(roleWidth)) << user.role << "\n";
    }

    out << divider << "\nTotal users: " << users_.size() << "\n";
}

bool UserManager::saveToFile(const std::string& filePath, std::string* errorMessage) const {
    try {
        std::filesystem::path path(filePath);
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path());
        }
    } catch (const std::filesystem::filesystem_error&) {
        setError(errorMessage, "Failed to create directory for '" + filePath + "'.");
        return false;
    }

    std::ofstream file(filePath, std::ios::trunc);
    if (!file.is_open()) {
        setError(errorMessage, "Could not open '" + filePath + "' for writing.");
        return false;
    }

    file << FILE_HEADER << '\n';
    for (const User& user : users_) {
        file << user.id << FIELD_DELIMITER
             << user.name << FIELD_DELIMITER
             << user.email << FIELD_DELIMITER
             << user.role << '\n';
    }

    file.flush();
    if (!file.good()) {
        setError(errorMessage, "Failed while writing user data to '" + filePath + "'.");
        return false;
    }
    return true;
}

bool UserManager::loadFromFile(const std::string& filePath, std::string* errorMessage) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        setError(errorMessage, "Could not open '" + filePath + "' for reading.");
        return false;
    }

    std::vector<User> loaded;
    std::unordered_set<int> seenIds;
    std::string line;
    std::size_t lineNumber = 0;

    while (std::getline(file, line)) {
        ++lineNumber;
        std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;
        }

        User user;
        if (!deserializeUser(trimmed, user)) {
            std::cerr << "Warning: Skipping invalid user record on line "
                      << lineNumber << " of '" << filePath << "'.\n";
            continue;
        }
        if (!seenIds.insert(user.id).second) {
            std::cerr << "Warning: Skipping duplicate user ID " << user.id
                      << " on line " << lineNumber << " of '" << filePath << "'.\n";
            continue;
        }

        loaded.push_back(std::move(user));
    }

    users_ = std::move(loaded);
    return true;
}

void runUserManagementMenu(UserManager& manager,
                           const std::string& dataFilePath,
                           std::istream& in,
                           std::ostream& out) {
    while (true) {
        out << "\n========== User Management ==========\n"
            << "1. Add User\n"
            << "2. Display All Users\n"
            << "3. Search User by ID\n"
            << "4. Update User\n"
            << "5. Delete User\n"
            << "6. Save Users to File\n"
            << "0. Back to Main Menu\n"
            << "=====================================\n";

        int choice = -1;
        if (!readInt(in, out, "Select an option: ", choice)) {
            out << "\nInput stream closed. Returning to main menu.\n";
            break;
        }

        bool keepRunning = true;
        switch (choice) {
            case 1:
                keepRunning = handleAddUser(manager, dataFilePath, in, out);
                break;
            case 2:
                manager.displayAllUsers(out);
                break;
            case 3:
                keepRunning = handleSearchUser(manager, in, out);
                break;
            case 4:
                keepRunning = handleUpdateUser(manager, dataFilePath, in, out);
                break;
            case 5:
                keepRunning = handleDeleteUser(manager, dataFilePath, in, out);
                break;
            case 6:
                saveUsers(manager, dataFilePath, out);
                break;
            case 0:
                return;
            default:
                out << "Invalid choice. Please enter a number between 0 and 6.\n";
                break;
        }

        if (!keepRunning) {
            out << "\nInput stream closed. Returning to main menu.\n";
            break;
        }
    }
}

}  // namespace grupi10
