#!/usr/bin/python3
# a script to ssh multiple servers over multiple tmux panes

import json
from subprocess import run
import argparse
import os

p = argparse.ArgumentParser(description='multiple tmux opener and synchroniser based on json file')
p.add_argument('-j', '--json', help='config json file to parse to get controllers, lists of robots, options...', required=True)
p.add_argument('-r', '--robots', nargs='*', help="id of one of more robots to send the files to (overides json file data if used)", required=False)


def main():
    args = p.parse_args()

    jsonfile = open(args.json)
    di = json.load(jsonfile)
    try:
        d = di["id"]
    except KeyError:
        print("Controller not found in json file, stopping.")
        raise

    try:
        robots = d
        if args.robots != [] and args.robots != None:
            print(f"Connecting only to: {', '.join(args.robots)}")
            robots = list(args.robots)
        print(robots)
        run("tmux new -s epucks -d", shell=True)
        run('tmux send-keys -t epucks "ssh %s@%s.%s" Enter'\
        % ( di["username"],di["base_ip"],robots[0] ), shell=True, check=True )

        for rob in robots[1:]:
            run('tmux split-window -h -t epucks "ssh %s@%s.%s"' % ( di["username"],di["base_ip"],rob ), shell=True, check=True)
            run('tmux select-layout tiled', shell=True)

        run('tmux set-window-option synchronize-panes on', shell=True) #sync typing in all panes
        run('tmux a', shell=True)
    except Exception as e:
        print(e)
        raise

if __name__ == "__main__":
    main()
