/* keyboard.h */
#ifndef KEYBOARD_H
#define KEYBOARD_H

void keyboard_init(void);
char keyboard_poll(void);   /* 0 = нет клавиши; '\b' '\n' '\t' или ASCII; 27 = ESC */

#endif
