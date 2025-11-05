#!/usr/bin/python3

# this script does :
#  - read and parse list of robots and associated controllers
#  - upload xml argos files, binary of experiment and lauching scripts to all the robots in the username folder
#

import json
import subprocess
import argparse
import os
import stat

p = argparse.ArgumentParser(description='script for uploading software and files to the e-pucks')
p.add_argument('-c', '--collection', help='Id of the collection that you want to upload', required=True)
p.add_argument('-j', '--json', help='config json file to parse to get information', required=True)
p.add_argument('-r', '--robots', nargs='*', help="id of one of more robots to send the files to (overides json file data if used)", required=False)


def main():
    args = p.parse_args()

    json_file = open(args.json)
    json_data = json.load(json_file)
    
    try:
        collection_data = json_data[args.collection]
    except KeyError:
        print(f"Collection {args.collection} not found in JSON file {args.json}. Stopping.")
        raise

    target_folder = collection_data['target_folder']  # where to place the files
    source_files = collection_data['source_files']  # what to upload

    try:
        robots = json_data["id"]
        username = json_data["username"]
        base_ip = json_data["base_ip"]
    except KeyError:
        print(f"Required key not found in JSON file {args.json}. Stopping.")
        raise

    if args.robots != [] and args.robots != None:
        print(f"Uploading only to: {', '.join(args.robots)}")
        robots = list(args.robots)

    for rob_id in robots:
        for file in source_files:
            print(f"Uploading to {rob_id}")
            # TODO: Check if target_folder exists or create if necessary
            # TODO: Parallelize this
            # TODO: Allow passwordless login to all epucks from tycho
            # print(f"scp -r {file} {username}@{base_ip}.{rob_id}:{target_folder}")
            try:
                subprocess.run(f"scp -r {file} {username}@{base_ip}.{rob_id}:{target_folder}", check=True, shell=True)
            except:
                print(f"Failed to connect to {rob_id}") 

if __name__ == "__main__":
    main()
