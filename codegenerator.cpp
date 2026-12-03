#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

struct Token
{
    string category;
    string value;
    int line;
};

class CodeGenerator
{
public:
    explicit CodeGenerator(const vector<Token>& input)
        : tokens(input), index(0), temporaryCount(0), labelCount(0)
    {
    }

    vector<string> generate()
    {
        while (current() != NULL)
        {
            if (has("struct") && index + 2 < tokens.size() &&
                tokens[index + 2].value == "shru")
            {
                structureDeclaration();
            }
            else
            {
                externalDeclaration();
            }
        }

        return output;
    }

private:
    const vector<Token>& tokens;
    size_t index;
    int temporaryCount;
    int labelCount;
    vector<string> output;

    Token* current()
    {
        return index < tokens.size()
                   ? const_cast<Token*>(&tokens[index])
                   : NULL;
    }

    bool has(const string& value) const
    {
        return index < tokens.size() && tokens[index].value == value;
    }

    bool match(const string& value)
    {
        if (!has(value))
            return false;
        ++index;
        return true;
    }

    Token* requireIdentifier()
    {
        Token* token = current();
        if (token == NULL ||
            (token->category != "IDENTIFIER" && token->value != "main"))
            fail("expected an identifier");
        ++index;
        return token;
    }

    void require(const string& value)
    {
        if (!match(value))
            fail("expected '" + value + "'");
    }

    void fail(const string& message) const
    {
        int line = index < tokens.size()
                       ? tokens[index].line
                       : (tokens.empty() ? 1 : tokens.back().line);
        ostringstream error;
        error << "Code generation error on line " << line
              << ": " << message << ".";
        throw runtime_error(error.str());
    }

    string readType()
    {
        if (match("int32"))
            return "int32";
        if (match("float32"))
            return "float32";
        if (match("struct"))
            return requireIdentifier()->value;
        fail("expected a type name");
        return "";
    }

    string newTemporary()
    {
        ostringstream name;
        name << "t" << ++temporaryCount;
        return name.str();
    }

    string newLabel()
    {
        ostringstream name;
        name << "L" << ++labelCount;
        return name.str();
    }

    void emit(const string& instruction)
    {
        output.push_back(instruction);
    }

    void structureDeclaration()
    {
        require("struct");
        requireIdentifier();
        require("shru");

        while (!has("khatam"))
        {
            if (current() == NULL)
                fail("expected 'khatam' to end the structure");
            readType();
            requireIdentifier();
            while (match(","))
                requireIdentifier();
            require(";");
        }

        require("khatam");
        require(";");
    }

    void externalDeclaration()
    {
        readType();
        string name = requireIdentifier()->value;

        if (match("("))
        {
            vector<string> parameters;
            if (!has(")"))
            {
                readType();
                parameters.push_back(requireIdentifier()->value);
                while (match(","))
                {
                    readType();
                    parameters.push_back(requireIdentifier()->value);
                }
            }
            require(")");

            if (match(";"))
                return;

            emit("function " + name + ":");
            for (size_t i = 0; i < parameters.size(); ++i)
                emit("param " + parameters[i]);
            block();
            emit("end " + name);
            return;
        }

        emit("global " + name);
        declarationTail(name);
    }

    void declarationTail(const string& firstName)
    {
        string name = firstName;
        while (true)
        {
            if (match("=") || match("medalo"))
                emit(name + " = " + expression());

            if (!match(","))
                break;
            name = requireIdentifier()->value;
            emit("global " + name);
        }
        require(";");
    }

    void block()
    {
        require("shru");
        while (!has("khatam"))
        {
            if (current() == NULL)
                fail("expected 'khatam' to end the block");
            statement();
        }
        require("khatam");
    }

    void variableDeclaration()
    {
        readType();
        string name = requireIdentifier()->value;
        emit("var " + name);

        while (true)
        {
            if (match("=") || match("medalo"))
                emit(name + " = " + expression());
            if (!match(","))
                break;
            name = requireIdentifier()->value;
            emit("var " + name);
        }
        require(";");
    }

    string qualifiedIdentifier()
    {
        string name = requireIdentifier()->value;
        while (match("."))
            name += "." + requireIdentifier()->value;
        return name;
    }

    void conditionalStatement()
    {
        require("agar");
        require("(");
        string condition = expression();
        require(")");
        string elseLabel = newLabel();
        string endLabel = newLabel();
        emit("ifFalse " + condition + " goto " + elseLabel);
        block();

        if (match("else"))
        {
            emit("goto " + endLabel);
            emit(elseLabel + ":");
            block();
            emit(endLabel + ":");
        }
        else
        {
            emit(elseLabel + ":");
        }
    }

    void loopStatement()
    {
        require("jabtak");
        string startLabel = newLabel();
        string endLabel = newLabel();
        emit(startLabel + ":");
        require("(");
        string condition = expression();
        require(")");
        emit("ifFalse " + condition + " goto " + endLabel);
        block();
        emit("goto " + startLabel);
        emit(endLabel + ":");
    }

    void outputStatement()
    {
        require("likho");
        emit("print " + expression());
        while (match(","))
            emit("print " + expression());
        require(";");
    }

    void inputStatement()
    {
        require("parho");
        emit("read " + qualifiedIdentifier());
        require(";");
    }

    void identifierStatement()
    {
        string name = requireIdentifier()->value;
        if (match("("))
        {
            callArguments(name);
            require(";");
            return;
        }

        while (match("."))
            name += "." + requireIdentifier()->value;

        if (!match("medalo") && !match("="))
            fail("expected an assignment operator");
        emit(name + " = " + expression());
        require(";");
    }

    void statement()
    {
        if (has("int32") || has("float32") || has("struct"))
        {
            variableDeclaration();
        }
        else if (has("agar"))
        {
            conditionalStatement();
        }
        else if (has("jabtak"))
        {
            loopStatement();
        }
        else if (has("likho"))
        {
            outputStatement();
        }
        else if (has("parho"))
        {
            inputStatement();
        }
        else if (match("return"))
        {
            emit("return " + expression());
            require(";");
        }
        else if (has("shru"))
        {
            block();
        }
        else if (current() != NULL &&
                 (current()->category == "IDENTIFIER" ||
                  current()->value == "main"))
        {
            identifierStatement();
        }
        else
        {
            fail("expected a statement");
        }
    }

    string parseBinary(string (CodeGenerator::*next)(),
                       const vector<string>& operators)
    {
        string left = (this->*next)();
        while (current() != NULL)
        {
            string operation = current()->value;
            bool recognized = false;
            for (size_t i = 0; i < operators.size(); ++i)
            {
                if (operation == operators[i])
                {
                    recognized = true;
                    break;
                }
            }
            if (!recognized)
                break;

            ++index;
            string right = (this->*next)();
            string result = newTemporary();
            emit(result + " = " + left + " " + operation + " " + right);
            left = result;
        }
        return left;
    }

    string expression()
    {
        return parseBinary(&CodeGenerator::andExpression,
                           vector<string>(1, "||"));
    }

    string andExpression()
    {
        return parseBinary(&CodeGenerator::equalityExpression,
                           vector<string>(1, "&&"));
    }

    string equalityExpression()
    {
        vector<string> operators;
        operators.push_back("==");
        operators.push_back("!=");
        return parseBinary(&CodeGenerator::relationalExpression, operators);
    }

    string relationalExpression()
    {
        vector<string> operators;
        operators.push_back("<");
        operators.push_back(">");
        operators.push_back("<=");
        operators.push_back(">=");
        return parseBinary(&CodeGenerator::additiveExpression, operators);
    }

    string additiveExpression()
    {
        vector<string> operators;
        operators.push_back("+");
        operators.push_back("-");
        return parseBinary(&CodeGenerator::multiplicativeExpression,
                           operators);
    }

    string multiplicativeExpression()
    {
        vector<string> operators;
        operators.push_back("*");
        operators.push_back("/");
        operators.push_back("%");
        return parseBinary(&CodeGenerator::unaryExpression, operators);
    }

    string unaryExpression()
    {
        if (has("!") || has("-") || has("+"))
        {
            string operation = tokens[index++].value;
            string operand = unaryExpression();
            string result = newTemporary();
            emit(result + " = " + operation + operand);
            return result;
        }
        return primaryExpression();
    }

    string primaryExpression()
    {
        Token* token = current();
        if (token == NULL)
            fail("expected an expression");

        if (token->category == "INTEGER" ||
            token->category == "FLOAT" ||
            token->category == "STRING")
        {
            ++index;
            return token->value;
        }

        if (token->category == "IDENTIFIER" || token->value == "main")
        {
            string name = tokens[index++].value;
            if (match("("))
                return callArguments(name);
            while (match("."))
                name += "." + requireIdentifier()->value;
            return name;
        }

        if (match("("))
        {
            string value = expression();
            require(")");
            return value;
        }

        fail("expected a number, string, identifier, or '('");
        return "";
    }

    string callArguments(const string& functionName)
    {
        vector<string> arguments;
        if (!has(")"))
        {
            arguments.push_back(expression());
            while (match(","))
                arguments.push_back(expression());
        }
        require(")");

        for (size_t i = 0; i < arguments.size(); ++i)
            emit("param " + arguments[i]);

        string result = newTemporary();
        ostringstream call;
        call << result << " = call " << functionName
             << ", " << arguments.size();
        emit(call.str());
        return result;
    }
};

bool readTokenFile(const string& path, vector<Token>& tokens)
{
    ifstream input(path.c_str());
    if (!input.is_open())
    {
        cerr << "Error: unable to open token file '" << path << "'.\n";
        return false;
    }

    string record;
    int recordNumber = 0;
    while (getline(input, record))
    {
        ++recordNumber;
        size_t firstTab = record.find('\t');
        size_t secondTab = firstTab == string::npos
                               ? string::npos
                               : record.find('\t', firstTab + 1);
        if (firstTab == string::npos || secondTab == string::npos)
        {
            cerr << "Error: invalid token format on line "
                 << recordNumber << ". Expected TYPE<TAB>LINE<TAB>LEXEME.\n";
            return false;
        }

        Token token;
        token.category = record.substr(0, firstTab);
        token.line = 0;
        string lineText = record.substr(firstTab + 1,
                                        secondTab - firstTab - 1);
        if (lineText.empty())
        {
            cerr << "Error: invalid source line on token-file line "
                 << recordNumber << ".\n";
            return false;
        }
        for (size_t i = 0; i < lineText.size(); ++i)
        {
            if (lineText[i] < '0' || lineText[i] > '9')
            {
                cerr << "Error: invalid source line on token-file line "
                     << recordNumber << ".\n";
                return false;
            }
            token.line = token.line * 10 + (lineText[i] - '0');
        }
        if (token.line < 1)
        {
            cerr << "Error: invalid source line on token-file line "
                 << recordNumber << ".\n";
            return false;
        }

        string encoded = record.substr(secondTab + 1);
        for (size_t i = 0; i < encoded.size(); ++i)
        {
            if (encoded[i] == '\\' && i + 1 < encoded.size())
            {
                char escaped = encoded[++i];
                if (escaped == 'n')
                    token.value += '\n';
                else if (escaped == 't')
                    token.value += '\t';
                else if (escaped == 'r')
                    token.value += '\r';
                else
                    token.value += escaped;
            }
            else
            {
                token.value += encoded[i];
            }
        }
        tokens.push_back(token);
    }

    if (input.bad())
    {
        cerr << "Error: unable to read token file '" << path << "'.\n";
        return false;
    }
    return true;
}

#ifndef CODEGENERATOR_LIBRARY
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
        vector<string> instructions = generator.generate();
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
#endif
