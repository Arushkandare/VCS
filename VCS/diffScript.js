const fs = require('fs');
const diff = require('diff');

// Get the file paths passed as arguments
const oldFilePath = process.argv[2];
const newFilePath = process.argv[3];

// Read the content from the old and new files
const oldContent = fs.readFileSync(oldFilePath, 'utf-8');
const newContent = fs.readFileSync(newFilePath, 'utf-8');

// Compute the diff between the old and new content
const differences = diff.diffWords(oldContent, newContent);

// Display the diff with color
differences.forEach(part => {
    if (part.added) {
        console.log("\x1b[32m+ " + part.value + "\x1b[0m"); // Green for added
    } else if (part.removed) {
        console.log("\x1b[31m- " + part.value + "\x1b[0m"); // Red for removed
    } else {
        console.log("\x1b[90m  " + part.value + "\x1b[0m"); // Grey for unchanged
    }
});
