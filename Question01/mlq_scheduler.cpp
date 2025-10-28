// mlq_scheduler.cpp
// Multilevel Queue (MLQ) Scheduling - FIXED VERSION

#include <iostream>
#include <vector>
#include <queue>
#include <iomanip>
#include <algorithm>
using namespace std;

// Set your roll number: true = even, false = odd
const bool ROLLNO_EVEN = true;
const int TIME_QUANTUM_Q2 = ROLLNO_EVEN ? 7 : 9;

int current_time = 0; // Global time

struct Process {
    int pid;
    string type;
    int arrival;
    int burst;
    int queue_no;
    int remaining;
    int completion = -1;
    int turnaround = 0;
    int waiting = 0;
    int start_time = -1;
};

struct GanttEntry {
    int start, end;
    int pid;
};

// Forward declaration
struct SRTFQueue;

// Global data
vector<Process> procs = {
    {1, "System", 0, 7, 1}, {2, "Interactive", 1, 3, 2}, {3, "Background", 2, 18, 3},
    {4, "System", 2, 5, 1}, {5, "Interactive", 4, 9, 2}, {6, "Background", 5, 11, 3},
    {7, "System", 6, 4, 1}, {8, "Interactive", 7, 6, 2}, {9, "Background", 8, 14, 3},
    {10, "Interactive", 9, 2, 2}
};
vector<Process*> proc_ptrs;
vector<GanttEntry> gantt;

queue<int> q1, q2, q3;
int rr_time = 0;
int current_pid = -1;

// SRTF Queue with access to current_time
struct SRTFQueue {
    priority_queue<pair<int, int>, vector<pair<int, int>>, greater<>> pq; // {remaining, pid}
    vector<Process*>& processes;

    SRTFQueue(vector<Process*>& p) : processes(p) {}

    void update() {
        while (!pq.empty()) pq.pop();
        for (auto* proc : processes) {
            if (proc->queue_no == 1 && proc->remaining > 0 && proc->arrival <= ::current_time) {
                pq.push({proc->remaining, proc->pid});
            }
        }
    }

    int get_next() {
        update();
        return pq.empty() ? -1 : pq.top().second;
    }
};

SRTFQueue* srtf_queue;

Process* get_process(int pid) {
    for (auto* p : proc_ptrs) if (p->pid == pid) return p;
    return nullptr;
}

void init_processes() {
    for (auto& p : procs) {
        p.remaining = p.burst;
        proc_ptrs.push_back(&p);
    }
    srtf_queue = new SRTFQueue(proc_ptrs);
}

void handle_arrivals() {
    for (auto* p : proc_ptrs) {
        if (p->arrival == current_time && p->remaining > 0) {
            if (p->queue_no == 1) q1.push(p->pid);
            else if (p->queue_no == 2) q2.push(p->pid);
            else if (p->queue_no == 3) q3.push(p->pid);
        }
    }
}

int select_next_process() {
    if (!q1.empty()) {
        int next = srtf_queue->get_next();
        if (next != -1) return next;
    }

    if (!q2.empty()) {
        if (current_pid == -1 || get_process(current_pid)->queue_no != 2) {
            current_pid = q2.front();
            rr_time = 0;
        }
        return current_pid;
    }

    if (!q3.empty()) {
        return q3.front();
    }

    return -1;
}

void simulate_mlq() {
    init_processes();
    int prev_pid = -1;
    int block_start = 0;

    while (true) {
        handle_arrivals();
        int next_pid = select_next_process();

        if (next_pid == -1) {
            bool all_done = true;
            for (auto* p : proc_ptrs) if (p->remaining > 0) all_done = false;
            if (all_done) break;

            if (prev_pid != -1) {
                gantt.push_back({block_start, current_time, prev_pid});
            }
            current_time++;
            prev_pid = -1;
            continue;
        }

        Process* proc = get_process(next_pid);

        if (prev_pid != next_pid) {
            if (prev_pid != -1) {
                gantt.push_back({block_start, current_time, prev_pid});
            }
            block_start = current_time;
            prev_pid = next_pid;
            if (proc->start_time == -1) proc->start_time = current_time;
        }

        proc->remaining--;
        current_time++;

        if (proc->queue_no == 2) {
            rr_time++;
            if (rr_time >= TIME_QUANTUM_Q2 || proc->remaining == 0) {
                if (proc->remaining > 0) {
                    q2.pop();
                    q2.push(next_pid);
                } else {
                    q2.pop();
                }
                rr_time = 0;
                current_pid = -1;
            }
        }

        if (proc->remaining == 0) {
            proc->completion = current_time;
            proc->turnaround = proc->completion - proc->arrival;
            proc->waiting = proc->turnaround - proc->burst;

            if (proc->queue_no == 3 && q3.front() == next_pid) {
                q3.pop();
            }
        }
    }

    if (prev_pid != -1) {
        gantt.push_back({block_start, current_time, prev_pid});
    }
}

// Output functions
void print_gantt() {
    cout << "Gantt Chart:\n";
    for (const auto& e : gantt) {
        cout << "[" << e.start << "-" << e.end << "] P" << e.pid << " ";
    }
    cout << "\n\n";
}

void print_process_table() {
    cout << "PID\tArrival\tBurst\tCT\tTAT\tWT\n";
    for (const auto& p : procs) {
        cout << "P" << p.pid << "\t" << p.arrival << "\t" << p.burst << "\t"
             << p.completion << "\t" << p.turnaround << "\t" << p.waiting << "\n";
    }
    cout << "\n";
}

void print_averages() {
    double avg_tat = 0, avg_wt = 0;
    for (const auto& p : procs) {
        avg_tat += p.turnaround;
        avg_wt += p.waiting;
    }
    avg_tat /= procs.size();
    avg_wt /= procs.size();

    cout << fixed << setprecision(2);
    cout << "Average Turnaround Time: " << avg_tat << "\n";
    cout << "Average Waiting Time: " << avg_wt << "\n";
}

int main() {
    cout << "=== Multilevel Queue (MLQ) Scheduling ===\n";
    simulate_mlq();
    print_gantt();
    cout << "Process Table:\n";
    print_process_table();
    print_averages();
    return 0;
}