#!/usr/bin/env bash

# Stop running services
mpdallexit
~/hadoop-3.4.1/sbin/stop-yarn.sh
~/hadoop-3.4.1/sbin/stop-dfs.sh

# Clear temp files on workers
~/rm-hadoop-tmp-files.sh ~/hadoop-3.4.1/etc/hadoop/workers

# Format new hadoop file system
~/hadoop-3.4.1/bin/hdfs namenode -format

# Edit ~/hadoop-3.4.1/etc/hadoop/workers and ~/mpd.hosts
cat ~/change-machine-num/workers > ~/hadoop-3.4.1/etc/hadoop/workers
cat ~/change-machine-num/mpd.hosts > ~/mpd.hosts

# Start dfs and yarn
~/hadoop-3.4.1/sbin/start-dfs.sh
~/hadoop-3.4.1/sbin/start-yarn.sh

# Configure the new hadoop file system
~/hadoop-3.4.1/bin/hdfs dfs -mkdir /user
~/hadoop-3.4.1/bin/hdfs dfs -mkdir /user/<username>
~/hadoop-3.4.1/bin/hdfs dfs -chown <username>:<username> /user/<username>
~/hadoop-3.4.1/bin/hdfs dfsadmin -setSpaceQuota 10g /user/<username>

# Turn on mpd with the correct amount of nodes
CSSmpdboot -n $1 -v

# Change conf file in the program folder
cat ~/change-machine-num/conf > ~/$2/conf
