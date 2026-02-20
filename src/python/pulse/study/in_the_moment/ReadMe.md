### Environment

Set up your python environment from the install/bin directory of your Pulse build

`install/bin$ export PYTHONPATH=$PWD/../python:$PWD`


### Generating Casualties

`python3 ../python/pulse/study/in_the_moment/triage_study_pipeline.py -ex -fp`
`python3 ../python/pulse/study/in_the_moment/triage_study_pipeline.py -num=10000`

This will generate a XXX_casualty.json file, where x is either `example` or the provided number, `10000`
A directory will be created using the same name.
This directory will contain an injuries and interventions folder.
The interventions folder was not used for this study.
The injuries folder contains 3 folders:
 - outputs: Contains a folder for each casualty that contains the log and csv file generated from the casualty scenario file.
 - scenarios: Contains a folder for each casualty that contains the scenario file used to generate this casualty and their injuries.
 - states: Contains a folder for each casualty that contains any state file the scenario was to generate
A exec_status.json file is located at the root of the injuries folder.
This file tracks all scenario execution status and associated results files.

### Post Processing Casualties

The triage_post_processor.py file takes in the XXX_casualty.json file and generates images, tables, markdown and align system input files.





Align System

Prompts: `https://github.com/ITM-Kitware/align-system/blob/main/align_system/prompt_engineering/tagging_prompts.py`
Protocol ICL: `https://github.com/ITM-Kitware/align-system/blob/main/align_system/resources/icl/tagging/train3.json`
Generating LLM Descriptions and Scoring: `https://github.com/ITM-Kitware/scratch/tree/master/tagging` 

Post Processing

HTML Generation

One a clean build, we need to prime the `install/bin/docs/html` directory with all the files needed.

This will add all the necessary files to that directory: `run validate null`

Once that is done, you can generate new html after each run of triage_post_processor.py with:

`doxygen .\docs\report.doxy`
