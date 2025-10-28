// mlfq_scheduler.cpp
// Multilevel Feedback Queue (MLFQ) with RR(Q1), SRTF(Q2), FCFS(Q3)
// Demotion, Promotion, Preemption

#include <iostream>
#include <vector>
#include <queue>
#include <iomanip>
#include <algorithm>
using namespace std;

const bool ROLLNO_EVEN = true;
const int TIME_QUANTUM_Q1 = ROLLNO_EVEN ? 6 : 5;
const int PROMOTION_THRESHOLD = 10;

struct Process {
    int pid;
    string type;
    int arrival;
    int burst;
    int remaining;
    int queue = 0; // 0 = Q1, 1 = Q2, 2 = Q3
    int completion = -1;
    int turnaround = 0;
    int waiting = 0;
    int start_time = -1;
    int last_scheduled = -1;
    int wait_start = -1;
    bool used_full_quantum = false;
};

struct GanttEntry {
    int start, end;
    int pid;
};

vector<Process> procs = {
    {1, "System", 0, 7}, {2, "Interactive", 1, 3}, {3, "Background", 2, 18},
    {4, "System", 2, 5}, {5, "Interactive", 4, 9}, {6, "Background", 5, 11},
    {7, "System", 6, 4}, {8, "Interactive", 7, 6}, {9, "Background", 8, 14},
    {10, "Interactive", 9, 2}
};
vector<Process*> proc_ptrs;
vector<GanttEntry> gantt;

int current_time = 0;
int current_pid = -1;
int quantum_used = 0;

// Queues
queue<int> q0, q1, q2; // Q1, Q2, Q3 (index 0,1,2)
priority_queue<pair<int, int>, vector<pair<int, int>>, greater<>> srtf_q; // {remaining, pid}

Process* get_process(int pid) {
    for (auto* p : proc_ptrs) if (p->pid == pid) return p;
    return nullptr;
}

void init() {
    for (auto& p : procs) {
        p.remaining = p.burst;
        p.queue = 0;
        proc_ptrs.push_back(&p);
    }
}

void handle_arrivals() {
    for (auto* p : proc_ptrs) {
        if (p->arrival == current_time && p->remaining > 0) {
            q0.push(p->pid);
            p->wait_start = current_time;
            // Preemption check: new high-priority arrival
            if (current_pid != -1 && get_process(current_pid)->queue > 0) {
                current_pid = -1;
                quantum_used = 0;
            }
        }
    }
}

// Update SRTF queue for Q2
void update_srtf() {
    while (!srtf_q.empty()) srtf_q.pop();
    for (auto* p : proc_ptrs) {
        if (p->queue == 1 && p->remaining > 0 && p->arrival <= current_time) {
            srtf_q.push({p->remaining, p->pid});
        }
    }
}

int select_next() {
    // Q1: RR
    if (!q0.empty()) {
        if (current_pid == -1 || get_process(current_pid)->queue != 0) {
            current_pid = q0.front();
            quantum_used = 0;
        }
        return current_pid;
    }

    // Q2: SRTF
    update_srtf();
    if (!srtf_q.empty()) {
        return srtf_q.top().second;
    }

    // Q3: FCFS
    if (!q2.empty()) {
        return q2.front();
    }

    return -1;
}

void check_promotion() {
    for (auto* p : proc_ptrs) {
        if (p->remaining > 0 && p->queue > 0) {
            int wait = current_time - p->wait_start;
            if (wait > PROMOTION_THRESHOLD) {
                p->queue--;
                p->wait_start = current_time;

                // Move to correct queue
                if (p->queue == 0) {
                    q0.push(p->pid);
                    // Remove from old
                    if (p->queue + 1 == 1) {
                        // Was in Q2, remove from SRTF
                    } else if (p->queue + 1 == 2) {
                        // Was in Q3
                        queue<int> temp;
                        while (!q2.empty()) {
                            int id = q2.front(); q2.pop();
                            if (id != p->pid) temp.push(id);
                        }
                        q2 = temp;
                    }
                } else if (p->queue == 1) {
                    // Promote from Q3 to Q2
                    queue<int> temp;
                    while (!q2.empty()) {
                        int id = q2.front(); q2.pop();
                        if (id != p->pid) temp.push(id);
                    }
                    q2 = temp;
                }

                // Preempt if needed
                if (current_pid != -1 && get_process(current_pid)->queue > p->queue) {
                    current_pid = -1;
                    quantum_used = 0;
                }
            }
        }
    }
}

void simulate_mlfq() {
    init();
    int prev_pid = -1;
    int block_start = 0;

    while (true) {
        handle_arrivals();
        check_promotion();

        int next_pid = select_next();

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
            proc->wait_start = -1;
        }

        proc->remaining--;
        current_time++;
        quantum_used++;

        // Q1: RR logic
        if (proc->queue == 0) {
            if (quantum_used >= TIME_QUANTUM_Q1 || proc->remaining == 0) {
                q0.pop();
                if (proc->remaining > 0) {
                    proc->queue = 1; // Demote to Q2
                    proc->wait_start = current_time;
                }
                quantum_used = 0;
                current_pid = -1;
            }
        }
        // Q2: SRTF preemption
        else if (proc->queue == 1) {
            update_srtf();
            if (!srtf_q.empty() && srtf_q.top().second != next_pid && srtf_q.top().first < proc->remaining + 1) {
                // Preempted
                current_pid = -1;
                quantum_used = 0;
            }
        }
        // Q3: FCFS (non-preemptive)
        else if (proc->queue == 2 && proc->remaining == 0) {
            q2.pop();
        }

        // Completion
        if (proc->remaining == 0) {
            proc->completion = current_time;
            proc->turnaround = proc->completion - proc->arrival;
            proc->waiting = proc->turnaround - proc->burst;

            if (proc->queue == 0 && quantum_used < TIME_QUANTUM_Q1) {
                proc->used_full_quantum = false;
            }

            // Remove from current queue
            if (proc->queue == 0) {
                queue<int> temp;
                while (!q0.empty()) {
                    int id = q0.front(); q0.pop();
                    if (id != next_pid) temp.push(id);
                }
                q0 = temp;
            } else if (proc->queue == 1) {
                // SRTF: auto-removed
            } else if (proc->queue == 2) {
                queue<int> temp;
                while (!q2.empty()) {
                    int id = q2.front(); q2.pop();
                    if (id != next_pid) temp.push(id);
                }
                q2 = temp;
            }
        }
    }

    if (prev_pid != -1) {
        gantt.push_back({block_start, current_time, prev_pid});
    }
}

// Output functions (same as MLQ)
void print_gantt() {
    cout << "Gantt Chart:\n";
    for (const auto& e : gantt) {
        cout << "[" << e.start << "–" << e.end << "] P" << e.pid << " ";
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
    cout << "=== Multilevel Feedback Queue (MLFQ) Scheduling ===\n";
    simulate_mlfq();
    print_gantt();
    cout << "Process Table:\n";
    print_process_table();
    print_averages();
    return 0;
}