#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdlib.h>
#include <string.h>
#include <ncurses.h>

// Dependencies:
// -     Ubuntu     |    Fedora     | 
// - libncurses-dev | ncurses-devel | 

// TODO
// - Test on laptop


#define HEADER_LINES 2
#define FOOTER_LINES 1
#define MAX_LINES 64
#define DELIM "\n"

void get_password(int rows, char* out, size_t out_size)
{
    mvprintw(rows-1, 0, "Password:");
    echo();
    curs_set(1);
    move(rows - 1, strlen("Password: "));
    // Write to the out ptr
    getnstr(out, out_size - 1);
    noecho();
    curs_set(0);
}

char* exec_command(const char* command)
{
    FILE* p_file = popen(command, "r");
    // Read stream from p_file
    if (!p_file) return NULL;

    size_t cap = 8192;
    size_t used = 0; // how many characters have been written to out
    char* out = malloc(cap); // For output {0} set all to 0
    if (!out) {
	// ALlocation error
	pclose(p_file);
	return NULL;
    }
    out[0] = '\0';

    char buf[512]; // temp read buffer
    
    // read lines from the pipe into buf until EOF or error / until NULL
    while (fgets(buf, sizeof(buf), p_file)) {
	size_t n = strlen(buf); // how many bytes have been read
	
	// Make more space if there isnt enough
	if (used + n > cap) { // if the used + the ammount read is greater than the out str 
	    // Increase cap if there is not enough memory
	    size_t new_cap = cap * 2;
	    while (used + n + 1 > new_cap) {
		new_cap *= 2;
	    }

	    // reallocate more memory
	    char* tmp = realloc(out, new_cap);
	    if (!tmp) {
		// ALlocation error
		free(out);
		pclose(p_file);
		return NULL;
	    }

	    out = tmp;
	    cap = new_cap;
	}

	memcpy(out + used, buf, n); // (destination, source, size)
	used += n;
	out[used] = '\0'; // re terminate the string
    }

    int err = pclose(p_file);
    if (err != 0) {
	// error closing p_file
	free(out);
	return NULL;
    }

    return out;
}

void setup_terminal()
{
    // Seting up terminal environment
    initscr(); // Start curses mode
    cbreak(); // read keys immidatly 
    noecho(); // don't print what the user types
    keypad(stdscr, TRUE); // enable arrow keys
    curs_set(0); // Hide blinking cursor
}

void dev_dbug(const char* text)
{
    FILE* fptr = fopen("/tmp/nmtui.txt", "w");
    if (!fptr) return;

    // Write some text to the file
    fprintf(fptr, "%s", text ? text : "");

    // Close the file
    fclose(fptr);
}

int connect(const char* SSID, const char* PASSWORD)
{
    char command[100];
    sprintf(command, "nmcli device wifi connect %s password %s", SSID, PASSWORD);
    char* output = exec_command(command);
    dev_dbug(output);

    return 0;
}

char* get_ssid(char* input)
{
    char* items[MAX_LINES];
    char* p = strtok(input, "  "); // Get first item
    int items_n = 0;

    while (p != NULL) {
	items[items_n] = p;
	items_n++;
	p = strtok(NULL, "  "); // get next item
    }
    items[items_n] = NULL; // Set last element to NULL
    
    if (items_n < 2) return NULL;

    size_t ssid_n = strlen(items[1]) + 1; // +1 for \0
    char* ssid = malloc(ssid_n);
    if (!ssid) return NULL;

    strcpy(ssid, items[1]);
    return ssid;
}

int main(void)
{
    setup_terminal();

    char* wifi_list = exec_command("nmcli device wifi list");
    if (!wifi_list) {
	// handle error
	perror("wifi_list");
	return 1;
    }

    // Format into list here
    char* items[MAX_LINES];
    char* p = strtok(wifi_list, DELIM); // Get first item
    int items_n = 0;

    while (p != NULL) {
	items[items_n] = p;
	items_n++;
	p = strtok(NULL, DELIM); // get next item
    }
    items[items_n] = NULL; // Set last element to NULL


    bool clicked = false;
    int selected = 0;
    int top = 0; // First item drawn on the screen
    int key; // For the key code


    while (1) {
	int rows, cols;
	getmaxyx(stdscr, rows, cols); // get current terminal size each loop so resizing doesn't break things
	(void)cols; // ?

	int visible_rows = rows - HEADER_LINES - FOOTER_LINES; // how many items we can show
	if (visible_rows < 1) visible_rows = 1; // we want at least 1 row

	// Keep selected scrolled into view
	if (selected < top) {
	    top = selected;
	} else if (selected >= top + visible_rows) {
	    top = selected - visible_rows + 1;
	}

	// wipe the screen and write headers
	clear();
	mvprintw(0, 0, "Basic List (Up/Down or j/k, q to quit) - %d/%d", selected + 1, items_n);
	mvprintw(1, 0, "--------------------------------------------");

	// CLICKED
	if (clicked == true) {
	    char password[64];
	    get_password(rows, password, sizeof(password));
	    // Get ssid
	    char* ssid = get_ssid(items[selected]);
	    if (!ssid) {
		mvprintw(rows-2, 0, "COULD NOT ALLOCATE SSID");
	    }
	    // Execute connect command
	    int err = connect(ssid, password);
	    if (err != 0) {
		mvprintw(rows-2, 0, "COULD NOT CONNECT");
	    }
	    clicked = false;
	}

	// Draw items
	for (int row = 0; row < visible_rows; row++) {
	    int index = top + row;
	    if (index >= items_n) break;

	    if (index == selected) {
		attron(A_REVERSE); // Swap forground and background colour
		mvprintw(HEADER_LINES + row, 2, "> %s", items[index]);
		attroff(A_REVERSE); // Return to background colour
	    } else {
		mvprintw(HEADER_LINES + row, 2, "  %s", items[index]);
	    }
	}

	refresh();
	key = getch();
	mvprintw(9, 0, "key: %d", key);

	switch (key) {
	    case KEY_UP:
	    case 'k':
		if (selected > 0) selected--; // if the line above exists select it
		break;
	    case KEY_DOWN:
	    case 'j':
		if (selected < items_n - 1) selected++; // if the line below exists select it
		break;
	    case KEY_ENTER:
	    case '\n':
	    case '\r':
		clicked = true;
		break;
	    case KEY_CANCEL:
		break;
	    case 'q':
		goto done;
	}
    }

done:
    endwin(); // Go back to normal terminal
    return 0;
}
