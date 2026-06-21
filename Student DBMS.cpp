#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <vector>
#include <mysql/jdbc.h>

using namespace std;
using namespace sql;
using namespace mysql;

static string hashPassword(const string& password)
{
    return "hashed_" + password;
}

class DatabaseManager 
{
private:
    MySQL_Driver* driver;
    Connection* con;

public:
    DatabaseManager() 
    {
        try 
        {
            driver = get_mysql_driver_instance();
            con = driver->connect("tcp://127.0.0.1:3306", "root", "Your password here");
            con->setSchema("StudentDBMS");
        }
        catch (SQLException& e) 
        {
            cerr << "DB migration error: " << e.what() << endl;
            exit(1);
        }
    }

    ~DatabaseManager() 
    {
        delete con;
    }

    Connection* getConnection() 
    {
        return con;
    }
};

class User 
{
protected:
    int id;
    string username;
    string role;
public:
    User(int id, string u, string r) : id(id), username(u), role(r) {}
    virtual void displayMenu() = 0;
    string getRole() 
    { 
        return role; 
    }
};

class Student : public User 
{
public:
    Student(int id, string u) : User(id, u, "Student") {}

    void displayMenu() override 
    {
        cout << "\n--- Student View ---" << endl;
        cout << "1. View my grades" << endl;
        cout << "2. Logout" << endl;
    }
};

class Admin : public User 
{
private:
    DatabaseManager* db;
public:
    Admin(int id, string u, DatabaseManager* db) : User(id, u, "Admin"), db(db) {}

    void displayMenu() override 
    {
        cout << "\n---  Admin View ---" << endl;
        cout << "1. Add new student" << endl;
        cout << "2. Logout" << endl;
    }
    void createStudent(string user, string pass, string fname, string lname) 
    {
        try 
        {
            Connection* con = db->getConnection();
            string hashed_pass = hashPassword(pass);
            con->setAutoCommit(false);
            PreparedStatement* pstmt = con->prepareStatement("INSERT INTO Users (username, password_hash, role) VALUES (?, ?, 'Student')");
            pstmt->setString(1, user);
            pstmt->setString(2, hashed_pass);
            pstmt->executeUpdate();
            delete pstmt;
            Statement* stmt = con->createStatement();
            ResultSet* res = stmt->executeQuery("SELECT LAST_INSERT_ID()");
            res->next();
            int newId = res->getInt(1);
            delete res;
            delete stmt;
            pstmt = con->prepareStatement("INSERT INTO Students (student_id, first_name, last_name) VALUES (?, ?, ?)");
            pstmt->setInt(1, newId);
            pstmt->setString(2, fname);
            pstmt->setString(3, lname);
            pstmt->executeUpdate();
            delete pstmt;
            con->commit();
            cout << "Student added successfully." << endl;

        }
        catch (SQLException& e) 
        {
            db->getConnection()->rollback();
            cerr << "Error adding student: " << e.what() << endl;
        }
    }
};

int main()
{
    DatabaseManager db;
    Connection* con = db.getConnection();

    string username, password;
    cout << "===================================" << endl;
    cout << "       University Portal Login     " << endl;
    cout << "===================================" << endl;
    cout << "UserName: ";
    cin >> username;
    cout << "Password: ";
    cin >> password;
    string hashed_pass = hashPassword(password);

    try
    {
        PreparedStatement* pstmt = con->prepareStatement("SELECT id, role FROM Users WHERE username = ? AND password_hash = ?");
        pstmt->setString(1, username);
        pstmt->setString(2, hashed_pass);
        ResultSet* res = pstmt->executeQuery();
        if (res->next())
        {
            int userId = res->getInt("id");
            string role = res->getString("role");
            User* loggedInUser = nullptr;
            if (role == "Admin")
            {
                loggedInUser = new Admin(userId, username, &db);
            }
            else if (role == "Student")
            {
                loggedInUser = new Student(userId, username);
            }
            else
            {
                cout << "Error: Unknown role assigned to user." << endl;
                return 1;
            }

            cout << "\nLogin successful! Welcome, " << username << " (" << role << ")" << endl;
            int choice = 0;
            while (choice != 2)
            {
                loggedInUser->displayMenu();
                cout << "Select an option: ";
                cin >> choice;
                if (role == "Admin")
                {
                    if (choice == 1)
                    {
                        string new_user, new_pass, fname, lname;
                        cout << "Enter new student username: "; cin >> new_user;
                        cout << "Enter new student password: "; cin >> new_pass;
                        cout << "Enter student first name: "; cin >> fname;
                        cout << "Enter student last name: "; cin >> lname;
                        Admin* adminUser = dynamic_cast<Admin*>(loggedInUser);
                        if (adminUser) 
                        {
                            adminUser->createStudent(new_user, new_pass, fname, lname);
                        }
                    }
                    else if (choice == 2)
                    {
                        cout << "Logging out..." << endl;
                    }
                    else
                    {
                        cout << "Invalid choice." << endl;
                    }
                }
                else if (role == "Student")
                {
                    if (choice == 1)
                    {
                        cout << "\nFetching your grades from the database..." << endl;
                    }
                    else if (choice == 2)
                    {
                        cout << "Logging out..." << endl;
                    }
                    else
                    {
                        cout << "Invalid choice." << endl;
                    }
                }
            }
            delete loggedInUser;
        }
        else
        {
            cout << "Wrong username or password." << endl;
        }
        delete res;
        delete pstmt;

    }
    catch (SQLException& e)
    {
        cerr << "Database authentication error: " << e.what() << endl;
    }

    return 0;
}