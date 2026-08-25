#!/usr/bin/env bash

~/hadoop-3.4.1/bin/hdfs dfs -rm /user/<username>/$2/*
~/hadoop-3.4.1/bin/hdfs dfs -mkdir /user/<username>/$2

echo "Uploading $1 to hadoop directory /user/<username>/$2"
start_time=$(date +%s.%N)

~/hadoop-3.4.1/bin/hdfs dfs -put $1 /user/<username>/$2

end_time=$(date +%s.%N)
elapsed_time=$(awk -v start="$start_time" -v end="$end_time" 'BEGIN { printf "%.6f", end - start }')

echo "Took ${elapsed_time} seconds to upload"
