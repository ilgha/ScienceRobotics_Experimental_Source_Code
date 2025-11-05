#!/usr/bin/python3

"""
This script transforms a .argos file from running simulations into running real robot experiments.
It also creates a number of helping files.
"""

import argparse
import subprocess
import os
import re
import shlex
import stat
import pathlib


import xml.etree.ElementTree
import xml.dom.minidom
import random



p = argparse.ArgumentParser(description='prepare your experiment files and helping array sheet.')
p.add_argument('-m', '--mission', help='the .argos file of the mission', required=True)
p.add_argument('-p', '--pathplanning', help='the .argos file for the path_planning with ITS', required=True)
p.add_argument('-n', '--number', help='number of experiments to run', required=True)
p.add_argument('-o', '--output-table', help='the file name for the table output file summing up all the experiments', required=True)
p.add_argument('-s', '--seed-file', help='the seed file', required=True)
p.add_argument('--seed', help='the seed for generating random exp order', required=False)


class Experiment:
    def __init__(self, controller_xml_tag, controller_xml_parameter, executable, controller_id, library):
        self.name = controller_xml_tag
        self.id = controller_id
        self.xmlparam = controller_xml_parameter
        self.executable = executable
        self.library = library
        self.controllers = None

    def load_net(self, net_folder):
        listdir = os.listdir(net_folder)
        folder = pathlib.Path(net_folder)
        self.controllers = [ "{}/{}".format(folder.name,net) for net in listdir ] 


def setup_experiment_information():
    ### define here all experiments to run and load FSM or GEN files
    exps = []

    exps.append(Experiment('poca_controller', 'net_path', 'poca', 'poca_cyclamen', '/home/trackingsystem/Ilyes/ScienceRobotics2025/argos-poca/build/src/libpoca_controller.so'))
    exps[0].load_net('/home/trackingsystem/Ilyes/ScienceRobotics2025/Foraging/controllers/cyclamen')

    exps.append(Experiment('poca_controller', 'net_path', 'poca', 'poca_tulip', '/home/trackingsystem/Ilyes/ScienceRobotics2025/argos-poca/build/src/libpoca_controller.so'))
    exps[1].load_net('/home/trackingsystem/Ilyes/ScienceRobotics2025/Foraging/controllers/tulip')

    exps.append(Experiment('poca_controller', 'net_path', 'poca', 'poca_lily', '/home/trackingsystem/Ilyes/ScienceRobotics2025/argos-poca/build/src/libpoca_controller.so'))
    exps[2].load_net('/home/trackingsystem/Ilyes/ScienceRobotics2025/Foraging/controllers/lily')

    exps.append(Experiment('poca_controller', 'net_path', 'poca', 'poca_daisy', '/home/trackingsystem/Ilyes/ScienceRobotics2025/argos-poca/build/src/libpoca_controller.so'))
    exps[3].load_net('/home/trackingsystem/Ilyes/ScienceRobotics2025/Foraging/controllers/daisy')

    exps.append(Experiment('poca_controller', 'net_path', 'poca', 'poca_dandel', '/home/trackingsystem/Ilyes/ScienceRobotics2025/argos-poca/build/src/libpoca_controller.so'))
    exps[4].load_net('/home/trackingsystem/Ilyes/ScienceRobotics2025/Foraging/controllers/dandel')
    
    return exps

def generate_mission_xml(i, xmlfile, seed, controllers, output, tycho_ip = "192.168.1.143"):
    e = xml.etree.ElementTree.parse(xmlfile)
    argos = e.getroot()
    fr = argos.find('framework')
    exp = fr.find('experiment')
    #set random seed in xml
    exp.set('random_seed', str(seed))
    # set virtual server information
    set_virtual_sensor_info(exp)

    #set controllers
    c = argos.find('controllers')
    sensors = c[0].find("sensors")
    actuators = c[0].find("actuators")
    params = c[0].find("params")
    while len(c):
        c.remove(c[0])
    
    for controller in controllers:
        con = xml.etree.ElementTree.SubElement(c, controller.name, {"id": controller.id, "library": controller.library})
        con.append(sensors)
        con.append(actuators)
        # con.append(params)
        xml.etree.ElementTree.SubElement(con, "params", {controller.xmlparam: controller.controllers[i]})

    # set epucks
    add_robots(argos, controllers[0].id)
    
    # add the physics_engine
    add_tycho_physics_engine(argos)
    
    # write pretty xml
    write_pretty_xml(e, output)

    return output


def set_virtual_sensor_info(exp, tycho_ip = "192.168.1.143"):
    exp.set("real_time", "true")
    exp.set("vss_host", tycho_ip)
    exp.set("vss_port", "4050")

def add_tycho_physics_engine(argos):
    physics_engines = argos.find("physics_engines")
    dyn2d = physics_engines.find("dynamics2d")
    physics_engines.remove(dyn2d)
    xml.etree.ElementTree.SubElement(physics_engines, "iridia_tracking_system", {"id": "its", "translate_x": "0", "translate_y": "0", "rotate_phi": "1.5708", "topic": "odometry/filtered"})


def add_robots(argos, controller_config):
    arena = argos.find("arena")
    distribute = arena.find("distribute")
    arena.remove(distribute)
    epucks = [28,33,34,40,48,51,52,57,72,76,77,80,82,83,84,85,86,87,88,89]
    tags = [36,33,22,41,37,26,13,40,31,30,17,45,23,25,38,43, 3,24,16,10]
    for epuck_id, tag in zip(epucks, tags):
        epuck = xml.etree.ElementTree.SubElement(arena, "e-puck\n", {"id": f"epuck_{tag}_{epuck_id}"})
        xml.etree.ElementTree.SubElement(epuck, "body", {"orientation": "0,0,0", "position": "0,0,0"})
        xml.etree.ElementTree.SubElement(epuck, "controller", {"config": controller_config})


def write_pretty_xml(etree, output):
    etree.write(output)
    dom = xml.dom.minidom.parse(output)
    with open(output, "w") as output_file:
        pretty_xml = dom.toprettyxml()
        list_of_strings = pretty_xml.split("\n")
        # replace all lines that contain nothing
        p = re.compile('^\s+$')
        for i, l in enumerate(list_of_strings):
            list_of_strings[i] = p.sub("", l)
        pretty_xml = "\n".join(list_of_strings)
        while "\n\n" in pretty_xml:
            pretty_xml = pretty_xml.replace("\n\n", "\n")
        output_file.write(pretty_xml)


def genXml_path_pla(i, xmlfile, seed, output):
    e = xml.etree.ElementTree.parse(xmlfile)
    argos = e.getroot()
    #set random seed in xml
    fr = argos.find('framework')
    exp = fr.find('experiment')
    exp.set('random_seed', str(seed))
    set_virtual_sensor_info(exp)
    add_robots(argos, "path")
    add_tycho_physics_engine(argos)
    write_pretty_xml(e, output)
    return output


def create_files_and_folders(table_file_name):
    #generate XML files and list all experiments to do
    try:
        os.mkdir("Robotfiles")
    except OSError:
        print("Robotfiles folder already exists, continuing..")

    try:
        os.mkdir("PCfiles")
    except OSError:
        print("PCfiles folder already exists, continuing..")
        
    with open(table_file_name, 'w') as ouput_table_file:
        ouput_table_file.write('| Num of exp | xml | seed | controller | score \n')
        ouput_table_file.write('| ---- | ---- | ---- | ---- | ---- \n')


if __name__ == "__main__":
    args = p.parse_args()
    xmlfile = args.mission
    xmlfile2 = args.pathplanning
    tablefile = args.output_table
    
    create_files_and_folders(tablefile)
    exps = setup_experiment_information()

    with open(args.seed_file, 'r') as f:
        seeds = f.read().splitlines()

    mission_name = re.search("(\S+)(\.xml|\.argos)",os.path.basename(xmlfile)).group(1)
    print(mission_name)
    
    # TODO: This is necessary for the MissionGenerator. Improve handling for normal missions
    mission_id = int(mission_name.split("_")[1])    

    experiments = []
    print(args.number)
    for i in range(int(args.number)):
        generatedxml = generate_mission_xml(i, xmlfile, seeds[i], exps, os.path.join('Robotfiles',"%s_%s.xml" % (mission_name,seeds[i])))
        gen_path_plaxml = genXml_path_pla(i, xmlfile2, seeds[i], os.path.join('PCfiles',"pathpla_%s_%s.xml" % (mission_name,seeds[i])))
        for exp in exps:
            experiments.append((seeds[i],exp,generatedxml,gen_path_plaxml))

    #suffle all experiments
    random.seed(args.seed)
    random.shuffle(experiments)

    #generate table of shuffled experiments and starting script for robots
    #generate script file for lauching on robots and on PC for position
    with open(tablefile, 'a') as ouput_table_file, open(os.path.join('Robotfiles',"startE_{}.sh".format(mission_id)), 'w') as robot_file, open(os.path.join('PCfiles','startPathPla_{}.sh'.format(mission_id)), 'w') as path_planning_file:
        robot_file.write("#!/bin/bash\n")
        path_planning_file.write("#!/bin/bash\n")
        for (i,(seed,exp,xml,pathxml)) in enumerate(experiments):
            ouput_table_file.write("| {} | {} | {} | {} | \n".format(i,xml,seed,exp.id))

            if i==0:
                robot_file.write('if [ "$1" == "0" ]; then controller/{} -i {} -c missions/{}\n'.format(exp.executable,exp.id,os.path.basename(xml)))
                path_planning_file.write('if [ "$1" == "0" ]; then exec argos3 -c {}\n'.format(os.path.abspath(pathxml)))
            else:
                robot_file.write('elif [ "$1" == "{}" ]; then controller/{} -i {} -c missions/{}\n'.format(i,exp.executable,exp.id,os.path.basename(xml)))
                path_planning_file.write('elif [ "$1" == "{}" ]; then exec argos3 -c {}\n'.format(i,os.path.abspath(pathxml)))
        robot_file.write('else echo "ERROR: Unknown expe number $1"\nfi')
        path_planning_file.write('else echo "ERROR: Unknown expe number $1"\nfi')
    
    st_file = os.stat(os.path.join('Robotfiles',"startE_{}.sh".format(mission_id)))
    os.chmod(os.path.join('Robotfiles',"startE_{}.sh".format(mission_id)), st_file.st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)

    st_file = os.stat(os.path.join('PCfiles','startPathPla_{}.sh'.format(mission_id)))
    os.chmod(os.path.join('PCfiles','startPathPla_{}.sh'.format(mission_id)), st_file.st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
