
Set up your python environment from the install/bin directory of your Pulse build

`install/bin$ export PYTHONPATH=$PWD/../python:$PWD`


Generating Example Patients

`python3 ../python/pulse/study/in_the_moment/triage_study_pipeline.py -ex -fp`


Post Processing

HTML Generation

One a clean build, we need to prime the `install/bin/docs/html` directory with all the files needed.

This will add all the necessary files to that directory: `run validate null`

Once that is done, you can generate new html after each run of triage_post_processor.py with:

`doxygen .\docs\report.doxy`
