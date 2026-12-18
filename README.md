# Task Management System – Grupi10

A console-based **Task Management System** written in C++17 as a collaborative group project by four students (Group 10). The application lets teams manage users, create and assign tasks, set priorities and deadlines, track task status and progress, search and filter tasks, generate project statistics, and persist data to disk.

## Project Overview

This application unifies four modular C++ components under the shared `grupi10` namespace:

1. **User Management** (`include/users.h`, `src/users.cpp`) – Manage team members (add, view, search, update, delete, save/load).
2. **Task Management** (`include/tasks.h`, `src/tasks.cpp`) – Create, view, edit, delete, search, assign tasks to users, and update task status.
3. **Priorities and Deadlines** (`include/priorities.h`, `src/priorities.cpp`) – Assign and update priorities (`Low`, `Medium`, `High`) and deadlines (`YYYY-MM-DD`) with strict calendar date validation, overdue/upcoming detection, sorting, and filtering.
4. **Reports and Statistics** (`include/reports.h`, `src/reports.cpp`) – Calculate project totals, completion percentage with ASCII progress bar, priority breakdown, deadline overview, and individual user statistics, with text-file report export.

`src/main.cpp` connects all four modules, automatically loads/saves data files, adds a combined task table view, a unified search & filter menu, and a guided **Quick Create Task** flow.

## Main Features

- **Team Member Management**
  - Add, display, search by ID, update, and delete team members with validation.
  - Persist users in `data/users.txt`.
- **Task Creation & Management**
  - Create tasks individually (via Task Management) or with full details in one step (**Quick Create Task**).
  - Assign tasks to existing team members (validated against `UserManager`) or leave unassigned (`0`).
  - Edit task title, description, assigned user, and status.
  - Delete tasks (orphaned priority/deadline metadata is automatically cleaned up).
  - Persist tasks in `data/tasks.txt`.
- **Task Status Tracking**
  - Track tasks across three states: **To Do** (`TaskStatus::Pending`), **In Progress** (`TaskStatus::InProgress`), and **Completed** (`TaskStatus::Completed`).
  - The combined view and Quick Create flow display `Pending` as `To Do` and accept `To Do`, `todo`, `Pending`, or `1`.
- **Priorities & Deadlines**
  - Assign and update priorities: `Low`, `Medium`, `High`.
  - Assign, update, and clear deadlines in `YYYY-MM-DD` format with real Gregorian calendar validation (month lengths and leap years).
  - Automatically identify **overdue** tasks and **upcoming** deadlines (configurable day window, default `7` days), excluding completed tasks.
  - Persist priorities and deadlines in `data/priorities.txt`.
- **Combined View, Search & Filtering**
  - View all tasks in a unified table showing ID, title, assigned user name, status, priority, deadline, and deadline state (`OVERDUE`, `Today`, days left, or `Done`).
  - Search by keyword (title or description, case-insensitive).
  - Filter by assigned user ID, status, priority, overdue tasks, or upcoming deadlines.
  - Sort tasks by priority (`High → Low`) or deadline (earliest first, undated tasks last).
- **Progress Tracking & Statistics**
  - Total users and total tasks, with counts for To Do, In Progress, Completed, and Unassigned tasks.
  - Overall completion rate displayed with an ASCII progress bar.
  - Priority breakdown (`High`, `Medium`, `Low`, `Not Set`).
  - Deadline overview listing overdue and upcoming tasks.
  - Per-user statistics (assigned, To Do, In Progress, Completed, overdue, completion %).
  - Export the full formatted report to `data/report.txt`.

## Technologies Used

- **C++17** – Core language (OOP, STL containers, `<filesystem>`, streams, `<functional>`).
- **g++ (GCC / MSYS2)** – Compiler (`-std=c++17 -Wall -Wextra -Wpedantic`).
- **Git & GitHub** – Version control and collaborative Pull Request workflow.
- **Visual Studio Code** – Development environment.

## Project Structure

```text
Grupi10/
├── data/
│   ├── priorities.txt   # taskId|priority|deadline
│   ├── tasks.txt        # id|title|description|assignedUserId|status|createdAt
│   └── users.txt        # id|name|email|role
├── include/
│   ├── priorities.h
│   ├── reports.h
│   ├── tasks.h
│   └── users.h
├── src/
│   ├── main.cpp
│   ├── priorities.cpp
│   ├── reports.cpp
│   ├── tasks.cpp
│   └── users.cpp
├── .gitignore
└── README.md
```

## How to Compile and Run

### 1. Compile

From the `Grupi10` project root:

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic src/*.cpp -Iinclude -o task-manager
```

On Windows PowerShell (explicit source files if wildcard expansion is not used):

```powershell
g++ -std=c++17 -Wall -Wextra -Wpedantic src/main.cpp src/users.cpp src/tasks.cpp src/priorities.cpp src/reports.cpp -Iinclude -o task-manager.exe
```

### 2. Run

On Windows:

```powershell
.\task-manager.exe
```

On macOS or Linux:

```bash
./task-manager
```

## How to Use the Application

When started, the program automatically loads any existing records from `data/users.txt`, `data/tasks.txt`, and `data/priorities.txt`. Use the Main Menu to navigate:

```text
========== Main Menu ==========
1. User Management
2. Task Management
3. Priorities and Deadlines
4. Reports and Statistics
5. View All Tasks (Combined Details)
6. Search and Filter Tasks
7. Quick Create Task (Full Details)
8. Save All Data
0. Save and Exit
```

### Recommended Workflow

1. Add team members under **1. User Management**.
2. Create tasks with assignee, status, priority, and optional deadline using **7. Quick Create Task (Full Details)** (or manage tasks and metadata separately via options **2** and **3**).
3. Monitor everything at a glance with **5. View All Tasks (Combined Details)** or narrow results with **6. Search and Filter Tasks**.
4. Track progress and export a summary via **4. Reports and Statistics**.
5. Choose **0. Save and Exit** to automatically save all changes to `data/`.

## Data File Formats

All data files are UTF-8 plain text using `|` delimiters with `#` comment headers:

- `data/users.txt`: `# id|name|email|role`
- `data/tasks.txt`: `# id|title|description|assignedUserId|status|createdAt`
- `data/priorities.txt`: `# taskId|priority|deadline`
- `data/report.txt`: Generated when exporting a report from the Reports menu (ignored by Git).

## Team Information

Developed collaboratively by **Group 10**:

| Team Member | Module | Files |
|---|---|---|
| Member 1 | User Management | `include/users.h`, `src/users.cpp`, `data/users.txt` |
| Member 2 | Task Management | `include/tasks.h`, `src/tasks.cpp`, `data/tasks.txt` |
| Member 3 | Priorities and Deadlines | `include/priorities.h`, `src/priorities.cpp`, `data/priorities.txt` |
| Member 4 | Reports and Statistics | `include/reports.h`, `src/reports.cpp` |
| Integration | Main Application & Docs | `src/main.cpp`, `.gitignore`, `README.md` |

## Repository

GitHub: https://github.com/yllzaazemi/Grupi10

---

**Developed by Group 10** – C++ Group Project
