/********************************************************************
 *  scheduler_with_gantt.cpp  —  FIXED VERSION
 ********************************************************************/

#include <iostream>
#include <iomanip>
#include <vector>
#include <queue>
#include <algorithm>
#include <SFML/Graphics.hpp>
using namespace std;

const bool ROLLNO_EVEN = true;                 // <-- change for odd roll-no
const int TQ_MLQ_Q2   = ROLLNO_EVEN ? 7 : 9;   // RR quantum for MLQ Q2
const int TQ_MLFQ_Q1  = ROLLNO_EVEN ? 6 : 5;   // RR quantum for MLFQ Q1
const int PROMOTION_THRESHOLD = 10;            // MLFQ promotion after 10 units

struct Process {
    int pid, arrival, burst, remaining;
    int ct = -1, tat = 0, wt = 0;
    int queue = 0;               
    int waitStart = -1;
    bool usedFullQuantum = false;
};

struct GanttBlock {
    int start, end, pid;
};

Process* findProc(vector<Process*>& procs, int pid) {
    auto it = find_if(procs.begin(), procs.end(),
                      [pid](Process* p){ return p->pid == pid; });
    return it != procs.end() ? *it : nullptr;
}

// ------------------------------------------------------------------
//  MLQ IMPLEMENTATION (Fixed)
// ------------------------------------------------------------------
void runMLQ(vector<GanttBlock>& gantt, vector<Process>& procs) {
    vector<Process*> ptrs;
    for (auto& p : procs) { p.remaining = p.burst; ptrs.push_back(&p); }

    int current_time = 0; // moved here before lambda

    using SRTFPair = pair<int,int>; // {remaining, pid}
    priority_queue<SRTFPair, vector<SRTFPair>, greater<>> srtf;

    auto updateSRTF = [&]() {
        while (!srtf.empty()) srtf.pop();
        for (auto* p : ptrs)
            if (p->queue == 1 && p->remaining > 0 && p->arrival <= current_time)
                srtf.push({p->remaining, p->pid});
    };

    queue<int> q1, q2, q3;
    int rrSlice = 0, curPID = -1;

    while (true) {
        // arrivals
        for (auto* p : ptrs)
            if (p->arrival == current_time && p->remaining > 0) {
                if (p->queue == 1) q1.push(p->pid);
                else if (p->queue == 2) q2.push(p->pid);
                else q3.push(p->pid);
            }

        // select next
        int next = -1;
        if (!q1.empty()) { updateSRTF(); if (!srtf.empty()) next = srtf.top().second; }
        else if (!q2.empty()) {
            if (curPID == -1 || findProc(ptrs, curPID)->queue != 2) {
                curPID = q2.front(); rrSlice = 0;
            }
            next = curPID;
        }
        else if (!q3.empty()) next = q3.front();

        if (next == -1) {                         
            bool done = true;
            for (auto* p : ptrs) if (p->remaining) done = false;
            if (done) break;
            current_time++;  continue;
        }

        Process* p = findProc(ptrs, next);
        if (gantt.empty() || gantt.back().pid != next)
            gantt.push_back({current_time, -1, next});

        p->remaining--;
        current_time++;

        if (p->queue == 2) {
            rrSlice++;
            if (rrSlice >= TQ_MLQ_Q2 || p->remaining == 0) {
                if (p->remaining > 0) { q2.pop(); q2.push(next); }
                else q2.pop();
                rrSlice = 0; curPID = -1;
            }
        }

        if (p->remaining == 0) {
            p->ct = current_time;
            p->tat = p->ct - p->arrival;
            p->wt  = p->tat - p->burst;
            if (p->queue == 3 && !q3.empty() && q3.front() == next) q3.pop();
        }

        gantt.back().end = current_time;
    }
}

// ------------------------------------------------------------------
//  MLFQ IMPLEMENTATION (Fixed)
// ------------------------------------------------------------------
void runMLFQ(vector<GanttBlock>& gantt, vector<Process>& procs) {
    vector<Process*> ptrs;
    for (auto& p : procs) { p.remaining = p.burst; p.queue = 0; ptrs.push_back(&p); }

    int current_time = 0; // moved here before lambda

    queue<int> q0, q2;                     
    using SRTFPair = pair<int,int>;
    priority_queue<SRTFPair, vector<SRTFPair>, greater<>> srtf;

    auto updateSRTF = [&]() {
        while (!srtf.empty()) srtf.pop();
        for (auto* p : ptrs)
            if (p->queue == 1 && p->remaining > 0 && p->arrival <= current_time)
                srtf.push({p->remaining, p->pid});
    };

    int quantum = 0, curPID = -1;

    while (true) {
        for (auto* p : ptrs)
            if (p->arrival == current_time && p->remaining > 0) {
                q0.push(p->pid);
                p->waitStart = current_time;
                if (curPID != -1 && findProc(ptrs, curPID)->queue > 0) {
                    curPID = -1; quantum = 0;
                }
            }

        for (auto* p : ptrs) {
            if (p->remaining && p->queue > 0 && p->waitStart != -1) {
                if (current_time - p->waitStart > PROMOTION_THRESHOLD) {
                    p->queue--;
                    p->waitStart = current_time;
                    if (p->queue == 0) q0.push(p->pid);
                    if (curPID != -1 && findProc(ptrs, curPID)->queue > p->queue) {
                        curPID = -1; quantum = 0;
                    }
                }
            }
        }

        int next = -1;
        if (!q0.empty()) {
            if (curPID == -1 || findProc(ptrs, curPID)->queue != 0) {
                curPID = q0.front(); quantum = 0;
            }
            next = curPID;
        } else {
            updateSRTF();
            if (!srtf.empty()) next = srtf.top().second;
        }
        if (next == -1 && !q2.empty()) next = q2.front();

        if (next == -1) {
            bool done = true;
            for (auto* p : ptrs) if (p->remaining) done = false;
            if (done) break;
            current_time++; continue;
        }

        Process* p = findProc(ptrs, next);
        if (gantt.empty() || gantt.back().pid != next)
            gantt.push_back({current_time, -1, next});

        p->remaining--;
        current_time++;
        quantum++;

        if (p->queue == 0) {
            if (quantum >= TQ_MLFQ_Q1 || p->remaining == 0) {
                q0.pop();
                if (p->remaining > 0) { p->queue = 1; p->waitStart = current_time; }
                quantum = 0; curPID = -1;
            }
        } else if (p->queue == 1) {
            updateSRTF();
            if (!srtf.empty() && srtf.top().second != next &&
                srtf.top().first < p->remaining + 1) {
                curPID = -1; quantum = 0;
            }
        } else if (p->queue == 2 && p->remaining == 0) {
            q2.pop();
        }

        if (p->remaining == 0) {
            p->ct = current_time;
            p->tat = p->ct - p->arrival;
            p->wt  = p->tat - p->burst;
        }

        gantt.back().end = current_time;
    }
}

// ------------------------------------------------------------------
//  TEXT OUTPUT
// ------------------------------------------------------------------
void printTextResult(const string& title,
                     const vector<GanttBlock>& gantt,
                     const vector<Process>& procs)
{
    cout << "=== " << title << " ===\n";
    cout << "Gantt Chart:\n";
    for (const auto& b : gantt)
        cout << "[" << b.start << "-" << b.end << "] P" << b.pid << " ";
    cout << "\n\nPID\tArrival\tBurst\tCT\tTAT\tWT\n";
    for (const auto& p : procs)
        cout << "P" << p.pid << "\t" << p.arrival << "\t" << p.burst
             << "\t" << p.ct << "\t" << p.tat << "\t" << p.wt << "\n";
    double sumT = 0, sumW = 0;
    for (const auto& p : procs) { sumT += p.tat; sumW += p.wt; }
    cout << fixed << setprecision(2);
    cout << "\nAverage Turnaround Time: " << sumT/procs.size() << "\n";
    cout << "Average Waiting Time: " << sumW/procs.size() << "\n\n";
}

// ------------------------------------------------------------------
//  MAIN
// ------------------------------------------------------------------
int main() {
    vector<Process> base = {
        {1,0,7}, {2,1,3}, {3,2,18}, {4,2,5}, {5,4,9},
        {6,5,11},{7,6,4}, {8,7,6}, {9,8,14},{10,9,2}
    };

    vector<Process> mlqProcs = base;
    mlqProcs[0].queue = 1; mlqProcs[1].queue = 2; mlqProcs[2].queue = 3;
    mlqProcs[3].queue = 1; mlqProcs[4].queue = 2; mlqProcs[5].queue = 3;
    mlqProcs[6].queue = 1; mlqProcs[7].queue = 2; mlqProcs[8].queue = 3;
    mlqProcs[9].queue = 2;

    vector<GanttBlock> gMLQ, gMLFQ;

    runMLQ(gMLQ, mlqProcs);
    runMLFQ(gMLFQ, base);

    printTextResult("Multilevel Queue (MLQ) Scheduling", gMLQ, mlqProcs);
    printTextResult("Multilevel Feedback Queue (MLFQ) Scheduling", gMLFQ, base);

    return 0;
}
