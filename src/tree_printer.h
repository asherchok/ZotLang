#pragma once
#include <iostream>
#include <string>
#include <vector>

// Draws the output of toString(), such as (+ 1 (* 2 3)), as a tree.
struct TreePrinter {
    struct Node {
        std::string label;
        std::vector<Node> children;
    };

    std::string text;
    size_t i = 0;

    void print(const std::string& s) {
        text = s;
        i = 0;
        Node root = read();
        std::cout << root.label << "\n";
        drawChildren(root, "");
    }

private:
    // One word: x, 3, +, "hi there", or a pair like x: Int and -> Int
    std::string word() {
        size_t start = i;
        if (text[i] == '"') {
            i = text.find('"', i + 1) + 1;
        } else {
            while (i < text.size() && text[i] != ' ' && text[i] != '(' && text[i] != ')') i++;
        }
        std::string w = text.substr(start, i - start);
        if (w == "->" || w.ends_with(':')) {
            i++;   // the space
            w += " " + word();
        }
        return w;
    }

    // Either a word, or ( label child child ... )
    Node read() {
        if (text[i] != '(') return {word(), {}};

        i++;   // (
        size_t start = i;
        Node node{word(), {}};
        // A parameter list has no label of its own
        if (node.label.empty() || node.label.find(": ") != std::string::npos) {
            node.label = "params";
            i = start;
        }
        while (text[i] != ')') {
            if (text[i] == ' ') i++;
            else node.children.push_back(read());
        }
        i++;   // )
        return node;
    }

    void drawChildren(const Node& node, const std::string& indent) {
        for (size_t c = 0; c < node.children.size(); c++) {
            bool last = c + 1 == node.children.size();
            std::cout << indent << (last ? "└─ " : "├─ ") << node.children[c].label << "\n";
            drawChildren(node.children[c], indent + (last ? "   " : "│  "));
        }
    }
};