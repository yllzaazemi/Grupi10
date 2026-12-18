#ifndef USERS_H
#define USERS_H

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

namespace grupi10 {

// Core User data model for Group 10.
// Integration notes:
// - Person 2 (Task Management): Task::assignedUserId maps to User::id
//   (0 = unassigned, so valid user IDs are always positive integers).
//   Pass `[&userManager](int id) { return userManager.userExists(id); }`
//   as the UserValidator callback to TaskManager functions.
// - Person 4 (Reports & Statistics): can read users via getAllUsers()
//   and findUserById().
struct User {
    int id = 0;
    std::string name;
    std::string email;
    std::string role;
};

// Default file path matching the repository structure in README.md.
constexpr const char* DEFAULT_USERS_FILE = "data/users.txt";

// Manages creation, display, search, update, deletion, validation,
// and persistent text-file storage of users.
class UserManager {
public:
    UserManager() = default;

    // Lookup and accessors.
    int generateNextId() const;
    bool userExists(int userId) const;
    std::size_t getUserCount() const;
    bool isEmpty() const;
    const std::vector<User>& getAllUsers() const;
    const User* findUserById(int userId) const;
    User* findUserById(int userId);

    // Core CRUD operations.
    bool addUser(const User& user, std::string* errorMessage = nullptr);
    bool createUser(const std::string& name,
                    const std::string& email,
                    const std::string& role,
                    std::string* errorMessage = nullptr,
                    int* createdUserId = nullptr);
    bool updateUser(int userId,
                    const std::string& newName,
                    const std::string& newEmail,
                    const std::string& newRole,
                    std::string* errorMessage = nullptr);
    bool deleteUser(int userId, std::string* errorMessage = nullptr);

    // Console display helpers.
    void displayUserDetails(const User& user, std::ostream& out = std::cout) const;
    void displayAllUsers(std::ostream& out = std::cout) const;

    // Persistent text-file storage (format: id|name|email|role).
    bool saveToFile(const std::string& filePath = DEFAULT_USERS_FILE,
                    std::string* errorMessage = nullptr) const;
    bool loadFromFile(const std::string& filePath = DEFAULT_USERS_FILE,
                      std::string* errorMessage = nullptr);

    // Validation and text helpers (scoped inside UserManager to avoid
    // symbol collisions with other Group 10 modules).
    static bool isValidUserId(int userId);
    static bool isValidName(const std::string& name);
    static bool isValidEmail(const std::string& email);
    static bool isValidRole(const std::string& role);
    static std::string trim(const std::string& text);

private:
    std::vector<User> users_;

    int findIndexById(int userId) const;
};

// Interactive console menu for User Management.
// Accepts custom streams for testing and easy integration into main.cpp.
void runUserManagementMenu(UserManager& manager,
                           const std::string& dataFilePath = DEFAULT_USERS_FILE,
                           std::istream& in = std::cin,
                           std::ostream& out = std::cout);

}  // namespace grupi10

#endif  // USERS_H
