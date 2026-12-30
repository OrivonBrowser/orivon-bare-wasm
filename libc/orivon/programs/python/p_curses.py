import curses, sys, os, locale
locale.setlocale(locale.LC_ALL, '')
def main(s):
    curses.start_color(); curses.init_pair(1, curses.COLOR_RED, curses.COLOR_BLACK)
    h, w = s.getmaxyx()
    s.addstr(0, 0, 'hello', curses.color_pair(1) | curses.A_BOLD)
    s.addstr(1, 0, 'uni: é ∑ ─')
    win = curses.newwin(3, 20, 3, 2); win.box(); win.addstr(1, 1, 'boxed'); s.refresh(); win.refresh()
    s.keypad(True)
    keys = []
    while True:
        k = s.getch()
        if k == ord('q'): break
        keys.append(curses.keyname(k).decode())
        s.addstr(6, 0, ' '.join(keys)[-60:]); s.refresh()
    return (h, w, keys)
r = curses.wrapper(main)
print('RESULT', r)
curses.setupterm('xterm', sys.__stdout__.fileno())
print('kbs', curses.tigetstr('kbs'))
