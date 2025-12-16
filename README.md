# How to prepare experiments:
- check the folder crosscompile for instructions on how to crosscompile your code for the e-puck
- using the upload.py script and the epucks.json file, upload your controller, the calibration files and your experiment files (TODO: Better explanation)
- upload also the path_planning files

# Prepare experiment and auxillary files
1) epucks.json
  - Copy the template epucks.json file from this repository into your experiment folder
  - Update the IDs of the robots used in your experiment
  - Update the tags of the robots used in your experiment
  - POSSIBLY: Update the base IP of the robots
  - Define a group for the cross-compiled control software: e.g.:
    "automode": {
        "target_folder" : "/home/root/jkuckling/controller/",
        "source_files" : [
          "/home/trackingsystem/jkuckling/AutoMoDe-FSM/build_epuck/src/automode"
        ]
    }
  - POSSIBLY: Define similar groups for other control software, calibrations
2) Prepare pathplanning files
  - the tracking system (argos3-tycho) comes with a template file for pathplanning
  - copy the template to your experiment folder
  - change the paths to the loop-functions and the VSS IP if necessary
  - in the <loop_functions> is the <pathplanning> tag and inside is a <distribute> tag. Adjust this tag and its contents to match your arena layout.
3) Generate mission files
  - copy the generate_experiment_files.py file into your experiment folder
  - create a folder missions and put your simulation .argos files there
  - edit your .argos files:
    - update the path of the loop-function to match the paths on tycho (e.g., write /home/trackingsystem/jkuckling/ instead of /home/jkuckling/)
    - if the file does not have visualization, put visualization
    - add the low_level_config to all sensors
  - in the file generate_experiment_files.py, in function setup_experiment_information, put the information about the controllers that you are using
    - for each controller that you intend to test, add the xml_tag, the parameter, the name of the executable (why?), the id in the controller tag and the path to the library (be careful to put the path on tycho)
    - TODO: Explain better
  - run ./generate_experiment_files.py for each .argos file
    - this generates two folders: RobotFiles and PCFiles
    - RobotFiles should be uploaded to the robot
    - PCFiles remain on tycho
    - example "./generate_experiment_files.py -m missions/DirGate_0.argos -p ../path_planning_dodecagonal_arena.argos -n 10 -o output_table.txt -s seeds.txt"
  - if you are using the mission_generator, then run generate_all_experiments instead
4) Upload files to robots
  - "python3 upload.py -c [item] -j epucks.json" (for all robot)
  - "./upload.py -j epucks.json -c [item] -r [id]" (for 1 robot)

# Running experiments:

1) Start tracking system
  - roslaunch tycho_launchers multi_camera.launch
2) Start recording node on tycho3
  - rosrun tycho_recorder recorder_node
3) Start pathplanning on tycho
  - PCfiles/startPathPla_23.sh 0
4) Start pathplanning on robots
  - ./start_path_planning.sh
5) Press play in argos3 on tycho
6) When robots are in position, press stop in argos3 on tycho
7) Start argos3 with mission on tycho
  - argos3 -c missions/mission23_8172.xml 
8) start argos3 with mission on robots
  - startE_23.sh 0
9) Press play in argos3 on tycho

# How to export videos from ROSBag
- Download rosbag2video https://github.com/mlaiacker/rosbag2video
- Run: ./rosbag2video/rosbag2video.py -r 1 -o mission_23/smac3.mp4 -t /camera_2/camera/image_rect_color --fps 15 mission_23/tycho-experiment-20220623-153247-smac3.bag
- rosbag2video will crash if the output file already exists
- you can speed up the video by setting -r to higher than 1 (-r 12 means video is 12x)
- the fps parameter controls how smooth the video is. At 15, it is like the camera records. At 25 frames are interpolated for a smoother experience. At 60 frames exporting takes long, but the video is very smooth. This also impacts the file size

# Old instructions

Replace paths to loopfunctions and IP in path_planning_dodecagonal_arena.argos
In your mission file:
- put all controllers
- add low_level_config with path to calibration
- replace distribute with the list of epucks - TODO: How to make this work with pathplanning?
- put VSS information in <experiment> tag:
    real_time="true"
    vss_host="10.0.0.95"
    vss_port="4050"
- put ITS information in <physics> tag:
    <iridia_tracking_system
            id="its"
            translate_x="0"
            translate_y="0"
            its_host="10.129.240.162"
            its_port="4040"
            topic="odometry/filtered"
        />



In ExpGen.py:
- Update the Experiment setup (controllers, paths to files, ...)

Use massupload for libs, robotfiles
Use massupload for chocolate/automode, evostick, pathpla (other controllers) [NOTE: because we cross-compiled before]


When everything is uploaded:
- start tracking system: ./server conf/resources.xml conf/track_from_stream.xml (delete data/record_only/* if necessary)
- on arena PC: argos3 -c missions/mission_0.argos (with correct mission)
- on E-Pucks: ./startE_0.sh 0 (with correct mission as first number and repetition/controller as second number)
- NOTE: startE_X.sh is only for the mission-generator. Normally it would just be startE.sh
How to run experiments
- Start roscore on tycho
    - $ roscore
- Launch the tracking system on tycho
    - $ roslaunch tycho_launchers multi_camera.launch 
- Laucnh the recording node on tycho
    - $ rosrun tycho_recorder recorder_node
- Launch argos3 on tycho
- Launch startE.sh on all e-pucks (they will connect to argos3 on tycho)
- Press play on tycho and run the experiment

# Copyright
© 2025 Université libre de Bruxelles - All Rights Reserved.
