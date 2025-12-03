#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <string>
#include <map>
#include <algorithm>
#include <unordered_map>
#include "json.hpp" // For JSON
#include <openssl/sha.h>
#include <iomanip>
#include <sstream>
#include <ctime>
#include <cstdlib>

using namespace std;

namespace fs = std::filesystem;
using json = nlohmann::json;

class Vcs
{
private:
    string repoPath;
    string objectsPath;
    string headPath;
    string indexPath;

    string hashObject(const string &content)
    {
        unsigned char hash[SHA_DIGEST_LENGTH];
        SHA1(reinterpret_cast<const unsigned char *>(content.c_str()), content.size(), hash);
        stringstream ss;
        for (int i = 0; i < SHA_DIGEST_LENGTH; ++i)
            ss << hex << setw(2) << setfill('0') << static_cast<int>(hash[i]);
        return ss.str();
    }

    void writeToFile(const string &path, const string &content)
    {
        ofstream file(path, ios::out);
        if (file.is_open())
        {
            file << content;
            file.close();
        }
    }

    string readFromFile(const string &path)
    {
        ifstream file(path, ios::in);
        if (!file.is_open())
            return "";
        stringstream buffer;
        buffer << file.rdbuf();
        file.close();
        return buffer.str();
    }

    json readJsonFromFile(const string &path)
    {
        string content = readFromFile(path);
        return content.empty() ? json::array() : json::parse(content);
    }

    void writeJsonToFile(const string &path, const json &j)
    {
        writeToFile(path, j.dump(4));
    }

public:
    Vcs(string repoPath = ".")
    {
        this->repoPath = (fs::path(repoPath) / ".vcs").string();            // .vcs is the name of the folder
        this->objectsPath = (fs::path(this->repoPath) / "objects").string(); // .vcs/objects is the name of the folder
        this->headPath = (fs::path(this->repoPath) / "HEAD").string();       // .vcs/HEAD is the name of the file
        this->indexPath = (fs::path(this->repoPath) / "index").string();     // .vcs/index is the name of the file
        init();
    }

    void init()
    {
        fs::create_directories(this->objectsPath); // Create the objects folder
        try
        {
            ofstream headFile(this->headPath, ios::app);   // Open the HEAD file
            ofstream indexFile(this->indexPath, ios::app); // Open the index file

            if (headFile.tellp() == 0)
                headFile << ""; // Initialize empty HEAD
            if (indexFile.tellp() == 0)
                indexFile << "[]"; // Initialize empty index as JSON array
        }
        catch (const exception &e)
        {
            cerr << "Already initialized the .vcs folder\n";
        }
    }

    void add(const string &fileToBeAdded)
    {
        ifstream file(fileToBeAdded);
        if (!file)
        {
            cerr << "File not found: " << fileToBeAdded << endl;
            return;
        }

        stringstream buffer;
        buffer << file.rdbuf();         // Read the file
        string fileData = buffer.str(); // Store the file data

        string fileHash = hashObject(fileData); // Get the hash of the file
        cout << "File hash: " << fileHash << endl;

        string newFileHashedObjectPath = (fs::path(this->objectsPath) / fileHash).string();
        ofstream objectFile(newFileHashedObjectPath);
        objectFile << fileData; // Write the file data to the object file

        updateStagingArea(fileToBeAdded, fileHash);
        cout << "File added successfully: " << fileToBeAdded << endl;
    }

    void updateStagingArea(const string &filePath, const string &fileHash)
    {
        ifstream indexFile(this->indexPath);
        json index;
        indexFile >> index; // Read the index file

        index.push_back({{"path", filePath}, {"hash", fileHash}});
        ofstream outFile(this->indexPath);
        outFile << index.dump(4); // Write the updated index to the index file
    }

    void commit(const string &message)
    {
        if (message.empty())
        {
            cerr << "Error: Commit message is empty." << endl;
            return;
        }
        else
        {
            cout << "Commit message: " << message << endl;
        }
    
        // Read the index file
        ifstream indexFile(this->indexPath);
        if (!indexFile.is_open())
        {
            cerr << "Error: Unable to open index file." << endl;
            return;
        }
    
        json index;
        indexFile >> index;
    
        string parentCommit = getCurrentHead();
    
        // Construct commit data
        json commitdata = {
            {"timestamp", getCurrentTimestamp()},
            {"message", message},
            {"files", index},
            // Assign an empty string if there is no parent commit
            {"parent", parentCommit.empty() ? "" : parentCommit}
        };
    
    
        // Compute the hash for the commit data
        string commitHash = hashObject(commitdata.dump());
        string commitPath = (fs::path(this->objectsPath) / commitHash).string();
    
        // Write the commit data to a file
        ofstream commitFile(commitPath);
        if (!commitFile.is_open())
        {
            cerr << "Error: Unable to create commit file." << endl;
            return;
        }
        commitFile << commitdata.dump(4);
    
        // Update the HEAD to the new commit hash
        ofstream headFile(this->headPath);
        if (!headFile.is_open())
        {
            cerr << "Error: Unable to update HEAD file." << endl;
            return;
        }
        headFile << commitHash;
    
        // Clear the index file for the next commit
        ofstream newIndexFile(this->indexPath);
        if (!newIndexFile.is_open())
        {
            cerr << "Error: Unable to clear index file." << endl;
            return;
        }
        newIndexFile << "[]";
    
        cout << "Commit successfully created: " << commitHash << endl;
    }   


    string getCurrentHead()
    {
        ifstream headFile(this->headPath);
        string head;
        getline(headFile, head);
        return head;
    }

    string getCurrentTimestamp()
    {
        time_t now = time(nullptr);
        tm *ltm = localtime(&now);

        stringstream ss;
        ss << 1900 + ltm->tm_year << "-" << setw(2) << setfill('0') << 1 + ltm->tm_mon << "-" // setFill jaga pe 0 daldo aur setw mein width bata do
           << setw(2) << setfill('0') << ltm->tm_mday << "T"
           << setw(2) << setfill('0') << ltm->tm_hour << ":"
           << setw(2) << setfill('0') << ltm->tm_min << ":"
           << setw(2) << setfill('0') << ltm->tm_sec;

        return ss.str();
    }

    void log()
    {
        string currentCommitHash = getCurrentHead();

        while (!currentCommitHash.empty())
        {
            string commitPath = (fs::path(this->objectsPath) / currentCommitHash).string();
            ifstream commitFile(commitPath);
            if (!commitFile.is_open())
            {
                cerr << "Error: Commit file not found: " << currentCommitHash << endl;
                break;
            }

            json commitData = json::parse(commitFile);

            cout << "---------------------\n";
            cout << "Commit: " << currentCommitHash << endl;
            cout << "Date: " << commitData["timestamp"] << endl;
            cout << "Commit message: " << commitData["message"] << "\n\n";

            if (!commitData["parent"].is_null())
            {
                currentCommitHash = commitData["parent"];
            }
            else
            {
                currentCommitHash = ""; // No parent commit
            }
        }
    }

    void showCommitDiff(const string &commitHash)
    {
        string commitContent = readFromFile((fs::path(objectsPath) / commitHash).string());
        if (commitContent.empty())
        {
            cout << "Commit not found" << endl;
            return;
        }

        json commitData = json::parse(commitContent);
        cout << "Changes in the last commit are:" << endl;

        for (const auto &file : commitData["files"])
        {
            string filePath = file["path"];
            string fileHash = file["hash"];
            string fileContent = readFromFile((fs::path(objectsPath) / fileHash).string());

            cout << "File: " << filePath << endl;
            cout << fileContent << endl;

            if (!commitData["parent"].is_null())
            {
                string parentCommitHash = commitData["parent"];
                string parentCommitContent = readFromFile((fs::path(objectsPath) / parentCommitHash).string());
                if (!parentCommitContent.empty())
                {
                    json parentCommitData = json::parse(parentCommitContent);
                    string parentFileContent = getParentFileContent(parentCommitData, filePath);

                    if (!parentFileContent.empty())
                    {
                        cout << "\nDiff:" << endl;
                        displayDiff(parentFileContent, fileContent);
                    }
                    else
                    {
                        cout << "New file in this commit" << endl;
                    }
                }
            }
            else
            {
                cout << "First commit" << endl;
            }
        }
    }

    string getParentFileContent(const json &parentCommitData, const string &filePath)
    {
        for (const auto &file : parentCommitData["files"])
        {
            if (file["path"] == filePath)
            {
                string fileHash = file["hash"];
                return readFromFile((fs::path(objectsPath) / fileHash).string());
            }
        }
        return "";
    }

    void displayDiff(const std::string &oldContent, const std::string &newContent)
    {
        // Create temporary files to store old and new content
        std::string oldFileName = "oldContent.txt";
        std::string newFileName = "newContent.txt";

        // Write old content to oldContent.txt
        std::ofstream oldFile(oldFileName);
        oldFile << oldContent;
        oldFile.close();

        // Write new content to newContent.txt
        std::ofstream newFile(newFileName);
        newFile << newContent;
        newFile.close();

        // Prepare the command to run the Node.js diff script
        std::string command = "node diffScript.js " + oldFileName + " " + newFileName;

        // Run the command using system()
        int result = system(command.c_str());

        if (result != 0)
        {
            std::cerr << "Error: Diffing failed!" << std::endl;
        }
        else
        {
            std::cout << "Diffing completed successfully!" << std::endl;
        }

        // Optionally, clean up temporary files
        std::remove(oldFileName.c_str());
        std::remove(newFileName.c_str());
    }

};

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        cout << "Usage: vcs <command> [args]" << endl;
        return 1;
    }

    string command = argv[1];
    Vcs vcs;

    if (command == "init")
    {
        vcs.init();
    }
    else if (command == "add" && argc == 3)
    {
        vcs.add(argv[2]);
    }
    else if (command == "commit" && argc == 3)
    {
        vcs.commit(argv[2]);
    }
    else if (command == "log")
    {
        vcs.log();
    }
    else if (command == "diff" && argc == 3)
    {
        vcs.showCommitDiff(argv[2]);
    }
    else
    {
        cout << "Unknown command" << endl;
    }

    return 0;
}