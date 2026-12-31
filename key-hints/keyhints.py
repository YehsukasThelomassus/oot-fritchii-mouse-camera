"""Builds the key-hint icons for the keys in KEYS below from the game file YOU pick, and installs them.
Everything stays on this PC. result.txt only gets plain status lines: no paths, names or contents."""
import os, sys, shutil, subprocess, threading, queue, tkinter as tk
from tkinter import filedialog
H = os.path.dirname(os.path.abspath(__file__)); W = os.path.join(H, 'work'); A = os.path.join(H, 'out_default'); B = os.path.join(H, 'out_final')
MOD = 'ButtonPrompts-KeyboardMouse'
KEYS = dict(button_a='f', button_b='mouse_forward', button_x='space', button_y='mouse_left', button_l='q', button_r='e', button_zl='mouse_back', button_zr='mouse_right',
            button_r3='mouse_middle', button_l3='h', button_plus='tab', button_minus='c', dpad_up='1', dpad_left='2', dpad_right='3', dpad_down='4',
            move_up='w', move_down='s', move_left='a', move_right='d')
ENV = dict(os.environ, OOT_WORK=W, ZSDIC=os.path.join(W, 'ZsDic.pack.zs'), PYTHONIOENCODING='utf-8'); NW = 0x08000000
def note(t):
    with open(os.path.join(H, 'result.txt'), 'a', encoding='utf-8') as f: f.write(t + '\n')
def running(): return any(x in subprocess.run(['tasklist', '/FO', 'CSV', '/NH'], capture_output=True, text=True, creationflags=NW).stdout.lower() for x in ('fritchii.exe', 'lichii.exe', 'eden.exe'))
def step(q, text, *args):
    q.put(text); p = subprocess.run([sys.executable.replace('pythonw', 'python'), *args], cwd=os.path.join(H, 'tools'), env=ENV, capture_output=True, text=True, encoding='utf-8', errors='replace', creationflags=NW)
    if p.returncode:
        last = (p.stderr.strip().splitlines() or ['?'])[-1]; note('FAILED at: %s | %s' % (text, last.split(':')[0][:60])); raise RuntimeError(text)
    note('ok: ' + text); return p.stdout
def clean():
    for d in (W, A, B): shutil.rmtree(d, ignore_errors=True)       # only folders this script made itself
def work(nup, user, q):
    DEST = os.path.join(user, 'load', '0400486024DEC000', MOD)
    try:
        clean(); os.makedirs(W)
        step(q, '1/5 Reading the icon files...', 'extract_game_files.py', nup)
        step(q, '2/5 Drawing the controls screen (1-3 minutes)...', 'build_mods_kbm.py', A)
        step(q, '3/5 Drawing your keys (1-3 minutes)...', os.path.join(H, 'keyhints.py'), '--icons')
        out = step(q, '4/5 Checking the result...', 'verify_mod.py', B)
        if 'ALL OK' not in out: note('FAILED check'); raise RuntimeError('check')
        q.put('5/5 Installing...')
        if running(): note('FAILED: emulator open'); raise RuntimeError('Fritchii is open. Close it and run this again')
        os.makedirs(os.path.dirname(DEST), exist_ok=True)
        if os.path.isdir(DEST): shutil.move(DEST, os.path.join(H, 'previous_%d' % int(__import__('time').time())))
        shutil.copytree(os.path.join(B, MOD), DEST); note('INSTALLED'); clean(); q.put('DONE')
    except Exception as e:
        clean(); q.put('ERR' + str(e))
def main():
    open(os.path.join(H, 'result.txt'), 'w').close(); note('opened')
    r = tk.Tk(); r.title('Zelda key hints'); r.geometry('640x230'); r.configure(bg='#1b1d21'); r.attributes('-topmost', True)
    l = tk.Label(r, text='Pick your Ocarina of Time game file (.nup).\n\nIt is only read on this PC. Nothing is uploaded or logged.', fg='white', bg='#1b1d21', font=('Segoe UI', 13), wraplength=600); l.pack(expand=True)
    b = tk.Button(r, text='Choose file...', font=('Segoe UI', 12)); b.pack(pady=14); q = queue.Queue()
    def go():
        n = filedialog.askopenfilename(parent=r, title='Ocarina of Time game file (.nup)', filetypes=[('Game file', '*.nup'), ('All files', '*.*')])
        u = n and filedialog.askdirectory(parent=r, title="The emulator's user folder (contains config and load)")
        if not u: return
        if not os.path.isdir(os.path.join(u, 'config')): l.config(text='That is not the user folder: it has no config folder in it.'); return
        b.pack_forget(); note('file chosen'); threading.Thread(target=work, args=(n, u, q), daemon=True).start()
    def poll():
        while not q.empty():
            t = q.get()
            if t == 'DONE': l.config(text='Done! The key hints are installed.\n\nTick ButtonPrompts-KeyboardMouse in the game\'s Add-Ons, then start the game.')
            elif t.startswith('ERR'): l.config(text='Something went wrong:\n' + t[3:] + '\n\nNothing was changed. See result.txt for the step that failed.')
            else: l.config(text=t)
        r.after(200, poll)
    b.config(command=go); poll(); r.mainloop(); note('window closed')
if __name__ == '__main__':
    if '--icons' in sys.argv:
        sys.path.insert(0, os.path.join(H, 'configurator')); import icons
        src, dst = os.path.join(A, MOD), os.path.join(B, MOD); icons.build(KEYS, W, src, dst)
    else: main()
