#define CODEGENERATOR_LIBRARY
#include "codegenerator.cpp"

#include <cstdlib>
#include <map>
#include <limits>
#include <cstdint>

bool readInteger(const string& text, long long& value)
{
    if (text.empty())
        return false;

    char* end = NULL;
    value = strtoll(text.c_str(), &end, 10);
    return end != text.c_str() && *end == '\0' &&
           value >= numeric_limits<int32_t>::min() &&
           value <= numeric_limits<int32_t>::max();
}

bool isTemporary(const string& name)
{
    return name.size() > 1 && name[0] == 't' &&
           name.find_first_not_of("0123456789", 1) == string::npos;
}

bool foldBinary(const string& operation, long long left,
                long long right, long long& result)
{
    if (operation == "+")
        result = left + right;
    else if (operation == "-")
        result = left - right;
    else if (operation == "*")
        result = left * right;
    else if (operation == "/" && right != 0)
        result = left / right;
    else if (operation == "%" && right != 0)
        result = left % right;
    else if (operation == "<")
        result = left < right;
    else if (operation == ">")
        result = left > right;
    else if (operation == "<=")
        result = left <= right;
    else if (operation == ">=")
        result = left >= right;
    else if (operation == "==")
        result = left == right;
    else if (operation == "!=")
        result = left != right;
    else if (operation == "&&")
        result = left != 0 && right != 0;
    else if (operation == "||")
        result = left != 0 || right != 0;
    else
        return false;

    return result >= numeric_limits<int32_t>::min() &&
           result <= numeric_limits<int32_t>::max();
}

string replaceKnownTemporary(
    const string& value, const map<string, string>& constants)
{
    map<string, string>::const_iterator known = constants.find(value);
    return known == constants.end() ? value : known->second;
}

string replaceTemporaryOperand(
    const string& instruction, const map<string, string>& constants)
{
    if (instruction.find('"') != string::npos)
        return instruction;

    istringstream words(instruction);
    ostringstream replaced;
    string word;
    bool first = true;
    while (words >> word)
    {
        if (!first)
            replaced << " ";
        replaced << replaceKnownTemporary(word, constants);
        first = false;
    }
    return replaced.str();
}

string optimizeAssignment(const string& instruction,
                          map<string, string>& constants)
{
    size_t equals = instruction.find(" = ");
    if (equals == string::npos)
        return instruction;

    string destination = instruction.substr(0, equals);
    string rightSide = instruction.substr(equals + 3);
    if (!rightSide.empty() && rightSide[0] == '"')
    {
        constants.erase(destination);
        return instruction;
    }

    istringstream words(rightSide);
    vector<string> parts;
    string part;
    while (words >> part)
        parts.push_back(part);

    if (parts.size() == 1)
    {
        parts[0] = replaceKnownTemporary(parts[0], constants);
    }
    else if (parts.size() == 2 &&
             (parts[0] == "-" || parts[0] == "+" || parts[0] == "!"))
    {
        parts[1] = replaceKnownTemporary(parts[1], constants);
        long long value = 0;
        if (readInteger(parts[1], value))
        {
            if (parts[0] == "-")
                value = -value;
            else if (parts[0] == "!")
                value = value == 0;
            if (value >= numeric_limits<int32_t>::min() &&
                value <= numeric_limits<int32_t>::max())
            {
                parts.clear();
                ostringstream folded;
                folded << value;
                parts.push_back(folded.str());
            }
        }
    }
    else if (parts.size() == 3)
    {
        parts[0] = replaceKnownTemporary(parts[0], constants);
        parts[2] = replaceKnownTemporary(parts[2], constants);

        long long left = 0;
        long long right = 0;
        long long result = 0;
        if (readInteger(parts[0], left) &&
            readInteger(parts[2], right) &&
            foldBinary(parts[1], left, right, result))
        {
            ostringstream folded;
            folded << result;
            parts.assign(1, folded.str());
        }
        else if ((parts[1] == "+" || parts[1] == "-") &&
                 readInteger(parts[2], right) && right == 0)
        {
            string simplified = parts[0];
            parts.clear();
            parts.push_back(simplified);
        }
        else if ((parts[1] == "*" || parts[1] == "/") &&
                 readInteger(parts[2], right) && right == 1)
        {
            string simplified = parts[0];
            parts.clear();
            parts.push_back(simplified);
        }
        else if (parts[1] == "*" &&
                 readInteger(parts[0], left) && left == 1)
        {
            string simplified = parts[2];
            parts.clear();
            parts.push_back(simplified);
        }
        else if (parts[1] == "+" &&
                 readInteger(parts[0], left) && left == 0)
        {
            string simplified = parts[2];
            parts.clear();
            parts.push_back(simplified);
        }
    }

    ostringstream optimized;
    optimized << destination << " =";
    for (size_t i = 0; i < parts.size(); ++i)
        optimized << " " << parts[i];
    string result = optimized.str();

    map<string, string>::const_iterator previous = constants.find(destination);
    if (parts.size() == 1 && previous != constants.end() &&
        previous->second == parts[0])
    {
        return "";
    }

    constants.erase(destination);
    if (parts.size() == 1 && parts[0] == destination)
        return "";

    if (parts.size() == 1)
    {
        long long value = 0;
        if (isTemporary(destination) && readInteger(parts[0], value))
            constants[destination] = parts[0];
    }
    if (rightSide.find("call ") != string::npos)
        constants.clear();

    return result;
}

vector<string> removeUnusedTemporaries(const vector<string>& instructions)
{
    vector<string> result = instructions;
    bool removed = true;

    while (removed)
    {
        removed = false;
        vector<string> kept;

        for (size_t i = 0; i < result.size(); ++i)
        {
            const string& instruction = result[i];
            size_t equals = instruction.find(" = ");
            if (equals != string::npos)
            {
                string destination = instruction.substr(0, equals);
                if (isTemporary(destination))
                {
                    int uses = 0;
                    for (size_t j = 0; j < result.size(); ++j)
                    {
                        istringstream words(result[j]);
                        string word;
                        bool firstWord = true;
                        while (words >> word)
                        {
                            if (j == i && firstWord)
                            {
                                firstWord = false;
                                continue;
                            }
                            firstWord = false;
                            if (word == destination)
                                ++uses;
                        }
                    }
                    if (uses == 0)
                    {
                        removed = true;
                        continue;
                    }
                }
            }
            kept.push_back(instruction);
        }

        result.swap(kept);
    }

    return result;
}

vector<string> optimize(const vector<string>& instructions)
{
    vector<string> optimized;
    map<string, string> constants;

    for (size_t i = 0; i < instructions.size(); ++i)
    {
        const string& instruction = instructions[i];
        if (instruction.find(" = ") != string::npos)
        {
            string simplified = optimizeAssignment(instruction, constants);
            if (!simplified.empty())
                optimized.push_back(simplified);
        }
        else
        {
            string simplified = instruction;
            if (instruction.find("print ") == 0 ||
                instruction.find("return ") == 0 ||
                instruction.find("param ") == 0 ||
                instruction.find("ifFalse ") == 0)
            {
                simplified = replaceTemporaryOperand(instruction, constants);
            }
            optimized.push_back(simplified);
            if (instruction.find(':') != string::npos ||
                instruction.find("goto ") == 0 ||
                instruction.find("ifFalse ") == 0 ||
                instruction.find("read ") == 0 ||
                instruction.find("function ") == 0 ||
                instruction.find("end ") == 0)
            {
                constants.clear();
            }
        }
    }

    return removeUnusedTemporaries(optimized);
}

int main(int argc, char* argv[])
{
    if (argc != 2 && argc != 3)
    {
        cerr << "Usage: " << argv[0]
             << " <tokens.txt> [tac.txt]\n";
        return 1;
    }

    vector<Token> tokens;
    if (!readTokenFile(argv[1], tokens))
        return 1;

    try
    {
        CodeGenerator generator(tokens);
        vector<string> instructions = optimize(generator.generate());
        ostream* destination = &cout;
        ofstream outputFile;
        if (argc == 3)
        {
            outputFile.open(argv[2]);
            if (!outputFile.is_open())
            {
                cerr << "Error: unable to create TAC file '"
                     << argv[2] << "'.\n";
                return 1;
            }
            destination = &outputFile;
        }

        for (size_t i = 0; i < instructions.size(); ++i)
            *destination << instructions[i] << '\n';

        if (!*destination)
        {
            cerr << "Error: could not finish writing TAC output.\n";
            return 1;
        }
    }
    catch (const runtime_error& error)
    {
        cerr << error.what() << '\n';
        return 1;
    }

    return 0;
}
