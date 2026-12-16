#include "basic/pregel-dev.h" // Pregel framework types and runtime helpers.
#include "ghost/ghost-dev.h" // Vertex mirroring support
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <set>
#include <unordered_set>
using namespace std; // Allow unqualified use of std symbols.

static const int MAX_ITERATIONS = 300;

// Global random number generator
static std::mt19937 GLOBAL_RNG((std::random_device())());

struct LPValue_pregel
{
    int label;
    map<int, int> incomingLabels; // Maps each label to how many of it there are incoming
    vector<VertexID> outgoingEdges;
    int rng_seed;
};

// input line format: vertexID \t numOfNeighbors neighbor1 neighbor2 ...
// output line format: v \t label(v) ...

ibinstream &operator<<(ibinstream &m, const LPValue_pregel &v) // Serialize vertex state
{
    m << v.label;
    m << v.rng_seed;
    m << v.outgoingEdges;
    m << v.incomingLabels;
    return m;
}

obinstream &operator>>(obinstream &m, LPValue_pregel &v) // Deserialize vertex state
{
    m >> v.label;
    m >> v.rng_seed;
    m >> v.outgoingEdges;
    m >> v.incomingLabels;
    return m;
}

// Serialization for pairs
inline ibinstream &operator<<(ibinstream &m, const std::pair<int, int> &p)
{
    m << p.first << p.second;
    return m;
}

// Deserialization for pairs
inline obinstream &operator>>(obinstream &m, std::pair<int, int> &p)
{
    m >> p.first >> p.second;
    return m;
}

//====================================

class LPVertex_pregel : public GVertex<VertexID, LPValue_pregel, vector<pair<int, int>>> // Label propagation vertex logic.
{
public:
    virtual void compute(MessageContainer &messages) // Execute one superstep.
    {
        if (step_num() == 1)
        {
            // On step 1, send my label to all neighbors if my value is not null
            pair<int, int> labelPair = {-1, value().label};
            broadcast(vector<pair<int, int>>(1, labelPair));
        }
        else if (step_num() == 2)
        {
            // On step 2, read all incoming labels and fill in the adjacent label map
            for (MessageIter itr = messages.begin(); itr != messages.end(); itr++)
            {
                for (vector<pair<int, int>>::iterator msgItr = itr->begin(); msgItr != itr->end(); ++msgItr)
                {
                    int toInsert = msgItr->second;
                    value().incomingLabels[toInsert]++; // Increments key's value or creates a pair with value 1
                }
            }
        }
        else if (step_num() >= MAX_ITERATIONS)
        {
            // If reached the max number of iterations, halt
            vote_to_halt();
        }
        else
        {
            // On all other steps
            // Read incoming messages and replace each old value with the new value
            for (MessageIter itr = messages.begin(); itr != messages.end(); itr++)
            {
                for (vector<pair<int, int>>::iterator msgItr = itr->begin(); msgItr != itr->end(); ++msgItr)
                {
                    int toDelete = msgItr->first;
                    int toInsert = msgItr->second;
                    value().incomingLabels[toInsert]++;
                    value().incomingLabels[toDelete]--;
                    if (value().incomingLabels[toDelete] <= 0)
                    {
                        value().incomingLabels.erase(toDelete);
                    }
                }
            }

            // Then, calculate the most frequent incoming labels
            // It should be whatever label (key) has the biggest number (value) in incomingLabels

            vector<int> maxLabels;
            int maxSize = -1;
            for (map<int, int>::iterator itr = value().incomingLabels.begin(); itr != value().incomingLabels.end(); itr++)
            {
                if (itr->second > maxSize)
                {
                    maxLabels.clear();
                    maxLabels.push_back(itr->first);
                    maxSize = itr->second;
                }
                else if (itr->second == maxSize)
                {
                    // If it's a tie for which label has more, include them both
                    maxLabels.push_back(itr->first);
                    maxSize = itr->second;
                }
            }

            // Choose a random label from the most frequently occuring
            // (although much of the time there will be only 1 to choose from)
            // Uses a laziness factor, a chance not to change the value
            int oldLabel = value().label;
            std::mt19937 gen(value().rng_seed + step_num()); // Seed randomizer with step num
            std::uniform_int_distribution<int> idxDist(0, 4);
            if (!maxLabels.empty() && idxDist(gen) != 0)
            {
                // Choose a random item from maxLabels
                std::uniform_int_distribution<size_t> idxDist(0, maxLabels.size() - 1);
                value().label = maxLabels[idxDist(gen)];
            }

            // If my label changed, send a message to all my neighbors with the old and new labels
            if (oldLabel != value().label)
            {
                broadcast(vector<pair<int, int>>(1, {oldLabel, value().label}));
            }
            // Vote to halt. Will wake up if a message occurs
            vote_to_halt();
        }
    }
};

//====================================

class LPCombiner_pregel : public Combiner<vector<pair<int, int>>> // Batch neighbor-list messages for the same vertex.
{
public:
    virtual void combine(vector<pair<int, int>> &old_msg, const vector<pair<int, int>> &new_msg)
    {
        old_msg.insert(old_msg.end(), new_msg.begin(), new_msg.end());
    }
};

class LPWorker_pregel : public GWorker<LPVertex_pregel> // Load input and emit output lines.
{
    char buf[100]; // Scratch buffer for formatted output.
public:
    // Parse one graph line into a vertex.
    virtual LPVertex_pregel *toVertex(char *line)
    {
        char *pch;
        pch = strtok(line, "\t"); // Split vertex id from neighbor list
        LPVertex_pregel *v = new LPVertex_pregel;
        v->id = atoi(pch);                  // Store the vertex id
        v->value().label = v->id;           // Start with the label as the vertex id
        v->value().rng_seed = GLOBAL_RNG(); // Seed the vertex's randomizer
        pch = strtok(NULL, " ");            // Read the neighbor count
        int num = atoi(pch);
        for (int i = 0; i < num; i++) // Read each neighbor id
        {
            pch = strtok(NULL, " ");
            v->value().outgoingEdges.push_back(atoi(pch)); // Append the outgoing edge.
            LPVertex_pregel::EdgeType edge; // These 3 lines needed for vertex mirroring
            edge.id = v->value().outgoingEdges.back();
            v->neighbors().push_back(edge);
        }
        return v;
    }

    // Write a vertex result line
    virtual void toline(LPVertex_pregel *v, BufferedWriter &writer)
    {
        sprintf(buf, "%d\t%d\n", v->id, v->value().label); // Format id and label
        writer.write(buf);                                 // Emit the line to the output file.
    }
};

void pregel_labelpropagation(string in_path, string out_path, bool use_combiner) // Run the label propagation job.
{
    WorkerParams param;
    param.input_path = in_path;
    param.output_path = out_path;
    param.force_write = true;
    param.native_dispatcher = false;
    set_ghost_threshold(16);
    LPWorker_pregel worker;
    LPCombiner_pregel combiner;
    if (use_combiner)
    {
        worker.setCombiner(&combiner);
    }
    worker.run(param); // Execute the Pregel computation.
}

void pregel_pagerank_report(string in_path, string out_path, string report_path, bool use_combiner) // Run the job and write a report
{
    WorkerParams param;
    param.input_path = in_path;
    param.output_path = out_path;
    param.force_write = true;
    param.native_dispatcher = false;
    set_ghost_threshold(16);
    LPWorker_pregel worker;
    LPCombiner_pregel combiner;
    if (use_combiner)
    {
        worker.setCombiner(&combiner);
    }
    worker.run(param); // GWorker provides the mirrored execution path.
}
