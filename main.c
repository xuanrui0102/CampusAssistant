#include "ui.h"

/* Program entry: UI owns the GTK event loop; feature modules remain independent. */
int main(int argc, char **argv)
{
    return ui_run(argc, argv);
}
