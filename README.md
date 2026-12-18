# Task Management System

A simple **Task Management System** developed in C++ as a group project. The application helps users organize tasks, assign responsibilities, manage deadlines, track progress, and view basic statistics.

## Project Overview

The goal of this project is to develop a console-based application that makes task organization easier. Users can create and manage tasks, assign them to team members, set priorities and deadlines, and monitor task completion.

The project is developed collaboratively by four students using C++ and GitHub.

## Main Features

- **User Management**
  - Add new users.
  - Display all users.
  - Update user information.
  - Remove users.

- **Task Management**
  - Create new tasks.
  - View all tasks.
  - Edit task information.
  - Delete tasks.
  - Assign tasks to users.
  - Update task status.

- **Priorities and Deadlines**
  - Set task priorities: Low, Medium, High.
  - Assign deadlines.
  - Identify overdue tasks.
  - Sort tasks by priority or deadline.

- **Reports and Statistics**
  - Display the total number of tasks.
  - Count completed and pending tasks.
  - Calculate task completion percentage.
  - Display statistics for individual users.

## Technologies Used

- **C++** – Main programming language.
- **Git** – Version control.
- **GitHub** – Team collaboration and source code management.
- **Visual Studio Code** – Code editor.

## Project Structure

The project will follow this structure:

```text
Grupi10/
│
├── src/
│   ├── main.cpp
│   ├── users.cpp
│   ├── tasks.cpp
│   ├── priorities.cpp
│   └── reports.cpp
│
├── include/
│   ├── users.h
│   ├── tasks.h
│   ├── priorities.h
│   └── reports.h
│
├── data/
│   └── tasks.txt
│
├── .gitignore
├── README.md
└── LICENSE
```

*Note: Files and folders will be added as development progresses.*

## Team Members and Responsibilities

The project is divided into four main modules to ensure that every team member has a clear responsibility.

| Team Member | Responsibility | Main Tasks |
|---|---|---|
| Member 1 | User Management | Add, view, update and delete users |
| Member 2 | Task Management | Create, view, edit, delete and assign tasks |
| Member 3 | Priorities and Deadlines | Manage priorities, deadlines and overdue tasks |
| Member 4 | Reports and Statistics | Generate reports and calculate statistics |

Each team member is responsible for implementing, testing and documenting their assigned module.

## Getting Started

### 1. Clone the Repository

```bash
git clone https://github.com/yllzaazemi/Grupi10.git
```

### 2. Open the Project Folder

```bash
cd Grupi10
```

### 3. Create Your Own Branch

Before starting work, create a separate branch for your task.

```bash
git checkout -b feature/your-module
```

Example:

```bash
git checkout -b feature/user-management
```

### 4. Compile the Project

After the source files and folders have been created, compile the project using:

```bash
g++ -std=c++17 src/*.cpp -Iinclude -o task-manager
```

### 5. Run the Application

On macOS or Linux:

```bash
./task-manager
```

On Windows:

```bash
task-manager.exe
```

## GitHub Collaboration Workflow

To keep the project organized, all team members should follow the same workflow.

### Step 1 – Get the Latest Changes

Before starting work:

```bash
git checkout main
git pull origin main
```

### Step 2 – Create a Branch

Each team member should work on their own feature branch.

```bash
git checkout -b feature/feature-name
```

### Step 3 – Make Changes

Implement your assigned functionality and test your code before sharing it.

### Step 4 – Commit Your Changes

```bash
git add .
git commit -m "Add user management functionality"
```

Use a clear commit message describing what you changed.

### Step 5 – Push Your Branch

```bash
git push -u origin feature/feature-name
```

### Step 6 – Create a Pull Request

- Open the repository on GitHub.
- Create a Pull Request from your feature branch into `main`.
- Explain what you implemented.
- Ask another team member to review your changes.
- Fix any issues identified during the review.
- Merge only after the changes have been reviewed and approved by the group.

### Important Team Rules

- Do not work directly on the `main` branch.
- Each member should use a separate branch for their assigned module.
- Do not modify another member's module without communicating first.
- Pull the latest changes before starting new work.
- Test your code before creating a Pull Request.
- Use meaningful commit messages.
- Communicate with the team when changing shared files or function interfaces.
- Keep the code organized and follow consistent naming conventions.

## Learning Objectives

Through this project, the team aims to improve practical programming and collaboration skills, including:

- Object-Oriented Programming (OOP).
- Functions and modular programming.
- Structures, arrays and vectors.
- File handling.
- Data organization and manipulation.
- Problem-solving and debugging.
- Git and GitHub collaboration.
- Code review and teamwork.

## Future Improvements

Possible improvements for future versions include:

- Saving and loading data from files.
- Search and filtering functionality.
- More advanced reports.
- Improved user interface.
- Additional task management features.

## Repository

GitHub: https://github.com/yllzaazemi/Grupi10

---

**Developed by Group 10**  
C++ Group Project
