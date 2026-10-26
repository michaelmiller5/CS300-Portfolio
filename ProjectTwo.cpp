//============================================================================
// Name        : ProjectTwo.cpp
// Author      : Michael Miller
// Version     : 1.0
// Description : ABCU Advising Assistance Program. Loads course data from a
//               CSV file into a vector, prints an alphanumerically sorted
//               course list, and prints a single course with its
//               prerequisites. Self-contained: no external parser or headers.
//============================================================================

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <set>
#include <algorithm>
#include <cctype>

using namespace std;

//============================================================================
// Course data structure
//============================================================================

// Holds the data parsed from a single line of the course file.
struct Course {
    string courseNumber;             // unique identifier, e.g. CSCI300
    string title;                    // course name
    vector<string> prerequisites;    // zero or more prerequisite course numbers
};

//============================================================================
// Helper functions
//============================================================================

// Remove leading/trailing spaces, tabs, and carriage returns from a field.
string trim(const string& text) {
    const string whitespace = " \t\r\n";
    size_t start = text.find_first_not_of(whitespace);
    if (start == string::npos) {
        return "";
    }
    size_t end = text.find_last_not_of(whitespace);
    return text.substr(start, end - start + 1);
}

// Convert a string to uppercase so course-number matching is case-insensitive.
string toUpper(string text) {
    transform(text.begin(), text.end(), text.begin(),
        [](unsigned char c) { return toupper(c); });
    return text;
}

// Split one comma-separated line into trimmed fields.
vector<string> splitLine(const string& line) {
    vector<string> fields;
    stringstream lineStream(line);
    string field;
    while (getline(lineStream, field, ',')) {
        fields.push_back(trim(field));
    }
    return fields;
}

//============================================================================
// Core program functions
//============================================================================

// Open the file, validate each line, and load valid courses into the vector.
// Invalid lines are reported and skipped so they never enter the structure.
// Returns true if the file was opened, false otherwise.
bool loadCourses(const string& fileName, vector<Course>& courses) {
    ifstream file(fileName);
    if (!file.is_open()) {
        cout << "Error: could not open file \"" << fileName << "\"." << endl;
        return false;
    }

    // Read every non-blank line into a list of token rows.
    vector<vector<string>> rows;
    string line;
    while (getline(file, line)) {
        if (trim(line).empty()) {
            continue;                        // skip blank lines
        }
        rows.push_back(splitLine(line));
    }
    file.close();

    // First pass: collect every course number so prerequisites can be verified.
    set<string> courseNumbers;
    for (const vector<string>& tokens : rows) {
        if (!tokens.empty() && !tokens[0].empty()) {
            courseNumbers.insert(tokens[0]);
        }
    }

    // Second pass: validate each line and build only the valid courses.
    vector<Course> loaded;
    set<string> seenNumbers;
    for (const vector<string>& tokens : rows) {
        bool isValid = true;

        // Check A: every line needs at least a course number and a title.
        if (tokens.size() < 2) {
            cout << "Format error: a line has fewer than two fields." << endl;
            continue;
        }

        string number = tokens[0];
        string title = tokens[1];

        if (number.empty()) {
            cout << "Format error: a line is missing its course number." << endl;
            isValid = false;
        }
        if (title.empty()) {
            cout << "Format error: course " << number << " is missing its title." << endl;
            isValid = false;
        }
        if (seenNumbers.count(number) > 0) {
            cout << "Format error: course " << number << " is listed more than once." << endl;
            isValid = false;
        }

        // Build the course object and verify each prerequisite exists.
        Course course;
        course.courseNumber = number;
        course.title = title;
        for (size_t i = 2; i < tokens.size(); ++i) {
            if (tokens[i].empty()) {
                continue;                    // skip empty prerequisite slots
            }
            if (courseNumbers.count(tokens[i]) == 0) {
                cout << "Format error: prerequisite " << tokens[i]
                    << " for course " << number << " does not exist in the file." << endl;
                isValid = false;
            }
            course.prerequisites.push_back(tokens[i]);
        }

        // Only store lines that passed every check.
        if (isValid) {
            loaded.push_back(course);
            seenNumbers.insert(number);
        }
    }

    courses = loaded;
    cout << courses.size() << " courses loaded." << endl;
    return true;
}

// Print every course in ascending alphanumeric order by course number.
void printCourseList(const vector<Course>& courses) {
    if (courses.empty()) {
        cout << "No course data loaded. Please choose option 1 first." << endl;
        return;
    }

    // Sort a copy so the stored order is left untouched.
    vector<Course> sortedCourses = courses;
    sort(sortedCourses.begin(), sortedCourses.end(),
        [](const Course& a, const Course& b) {
            return a.courseNumber < b.courseNumber;
        });

    cout << "Here is a sample schedule:" << endl << endl;
    for (const Course& course : sortedCourses) {
        cout << course.courseNumber << ", " << course.title << endl;
    }
}

// Look up one course by number and print its title and prerequisites.
void printCourse(const vector<Course>& courses, const string& rawNumber) {
    if (courses.empty()) {
        cout << "No course data loaded. Please choose option 1 first." << endl;
        return;
    }

    string number = toUpper(trim(rawNumber));    // case-insensitive lookup
    for (const Course& course : courses) {
        if (course.courseNumber == number) {
            cout << course.courseNumber << ", " << course.title << endl;
            cout << "Prerequisites: ";
            if (course.prerequisites.empty()) {
                cout << "None";
            }
            else {
                for (size_t i = 0; i < course.prerequisites.size(); ++i) {
                    cout << course.prerequisites[i];
                    if (i + 1 < course.prerequisites.size()) {
                        cout << ", ";
                    }
                }
            }
            cout << endl;
            return;
        }
    }

    cout << "Course " << number << " was not found." << endl;
}

//============================================================================
// Main menu loop
//============================================================================

int main() {
    vector<Course> courses;
    string choice;

    cout << "Welcome to the course planner." << endl;

    while (true) {
        // Display the menu.
        cout << endl;
        cout << "  1. Load Data Structure." << endl;
        cout << "  2. Print Course List." << endl;
        cout << "  3. Print Course." << endl;
        cout << "  9. Exit" << endl;
        cout << endl;
        cout << "What would you like to do? ";

        getline(cin, choice);
        choice = trim(choice);

        if (choice == "1") {
            string fileName;
            cout << "Enter the name of the course data file: ";
            getline(cin, fileName);
            loadCourses(trim(fileName), courses);
        }
        else if (choice == "2") {
            printCourseList(courses);
        }
        else if (choice == "3") {
            string number;
            cout << "What course do you want to know about? ";
            getline(cin, number);
            printCourse(courses, number);
        }
        else if (choice == "9") {
            cout << "Thank you for using the course planner!" << endl;
            break;
        }
        else {
            cout << choice << " is not a valid option." << endl;
        }
    }

    return 0;
}