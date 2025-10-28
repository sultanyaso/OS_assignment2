#include <iostream>
#include <queue>
#include <vector>
#include <iomanip>
#include <string>

using namespace std;

// Process States
enum ProcessState { NEW, READY, RUNNING, WAITING, TERMINATED };

// Process Control Block (PCB) as a Class
class PCB {
public:
    string pid;
    ProcessState state;
    int arrivalTime;
    int burstTime;
    int remainingTime;
    bool ioRequired;
    bool interruptEvent;
    int ioStartTime = -1;
    int waitingStartTime = -1;
    int completionTime = -1;
    int waitingTime = 0;
    int turnaroundTime = 0;

    PCB(string id, int arrival, int burst, bool io, bool interrupt)
        : pid(id), arrivalTime(arrival), burstTime(burst), remainingTime(burst),
          ioRequired(io), interruptEvent(interrupt) {
        state = NEW;
    }

    void updateState(ProcessState newState) {
        state = newState;
    }

    void displayInfo() const {
        string stateStr;
        switch (state) {
            case NEW: stateStr = "NEW"; break;
            case READY: stateStr = "READY"; break;
            case RUNNING: stateStr = "RUNNING"; break;
            case WAITING: stateStr = "WAITING"; break;
            case TERMINATED: stateStr = "TERMINATED"; break;
        }
        cout << "Process " << pid << " ~> State: " << stateStr;
    }
};

int main() {
    cout << "------------------------------------------------------------\n";
    cout << "Process State Transitions and Queue Management in OS\n";
    cout << "(Using FCFS Scheduling Algorithm)\n";
    cout << "------------------------------------------------------------\n";

    // Define processes: {PID, Arrival, Burst, I/O?, Interrupt?}
    vector<PCB> processes = {
        PCB("P1", 0, 6, false, false),
        PCB("P2", 1, 5, true,  false),
        PCB("P3", 3, 4, false, true ),
        PCB("P4", 5, 7, true,  false),
        PCB("P5", 7, 3, false, false)
    };

    queue<PCB*> readyQueue;
    queue<PCB*> waitingQueue;

    int currentTime = 0;
    int completed = 0;
    PCB* running = nullptr;

    // For I/O simulation: assume I/O takes 5 time units
    const int IO_DURATION = 5;

    // Track which processes have arrived
    int nextProcessIndex = 0;

    while (completed < processes.size()) {
        // 1. Check for new arrivals
        while (nextProcessIndex < processes.size() && 
               processes[nextProcessIndex].arrivalTime <= currentTime) {
            PCB* p = &processes[nextProcessIndex];
            p->updateState(READY);
            readyQueue.push(p);
            p->displayInfo();
            cout << " ~> READY QUEUE\n";
            nextProcessIndex++;
        }

        // 2. Handle I/O completion
        if (!waitingQueue.empty()) {
            PCB* frontWait = waitingQueue.front();
            if (frontWait->ioStartTime == -1) {
                frontWait->ioStartTime = currentTime;
            }
            if (currentTime - frontWait->ioStartTime >= IO_DURATION) {
                waitingQueue.pop();
                frontWait->updateState(READY);
                readyQueue.push(frontWait);
                frontWait->displayInfo();
                cout << " ~> I/O COMPLETED ~> READY QUEUE\n";
                frontWait->ioStartTime = -1;
            }
        }

        // 3. If no process running and ready queue not empty, dispatch
        if (running == nullptr && !readyQueue.empty()) {
            running = readyQueue.front();
            readyQueue.pop();
            running->updateState(RUNNING);
            running->displayInfo();
            cout << " ~> SELECTED BY CPU ~> RUNNING\n";
        }

        // 4. Execute running process (if any)
        if (running != nullptr) {
            running->remainingTime--;

            // Check for I/O request (e.g., after 2 time units of execution)
            if (running->ioRequired && running->remainingTime == running->burstTime - 2) {
                running->updateState(WAITING);
                running->displayInfo();
                cout << " ~> I/O REQUESTED ~> WAITING QUEUE\n";
                waitingQueue.push(running);
                running = nullptr;
                continue;
            }

            // Check for interrupt (e.g., at time = 2 for P3)
            if (running->interruptEvent && running->pid == "P3" && currentTime == 5) {
                running->updateState(READY);
                running->displayInfo();
                cout << " ~> INTERRUPT OCCURRED ~> PREEMPTED TO READY QUEUE\n";
                readyQueue.push(running);
                running = nullptr;
                continue;
            }

            // Check if burst completed
            if (running->remainingTime <= 0) {
                running->completionTime = currentTime + 1;
                running->turnaroundTime = running->completionTime - running->arrivalTime;
                running->updateState(TERMINATED);
                running->displayInfo();
                cout << " ~> EXECUTED SUCCESSFULLY ~> TERMINATED\n";
                completed++;
                running = nullptr;
            }
        }

        // 5. Update waiting time for processes in ready queue
        queue<PCB*> temp = readyQueue;
        while (!temp.empty()) {
            PCB* p = temp.front(); temp.pop();
            if (p->waitingStartTime == -1 && p->state == READY) {
                p->waitingStartTime = currentTime;
            }
            if (p->state == READY) {
                p->waitingTime++;
            }
        }

        currentTime++;
        
        // Safety break
        if (currentTime > 1000) break;
    }

    // Finalize waiting time for processes that finished
    for (auto& p : processes) {
        if (p.state == TERMINATED && p.completionTime != -1) {
            p.waitingTime = p.turnaroundTime - p.burstTime;
        }
    }

    // Display Summary Table
    cout << "------------------------------------------------------------\n";
    cout << "Process Summary:\n";
    cout << "------------------------------------------------------------\n";
    cout << "| PID | Arrival | Burst | Waiting | Turnaround | Completion |\n";
    cout << "------------------------------------------------------------\n";

    double totalWaiting = 0, totalTurnaround = 0;
    for (const auto& p : processes) {
        cout << "| " << left << setw(3) << p.pid
             << "| " << setw(7) << p.arrivalTime
             << "| " << setw(5) << p.burstTime
             << "| " << setw(7) << p.waitingTime
             << "| " << setw(10) << p.turnaroundTime
             << "| " << setw(10) << p.completionTime << " |\n";
        totalWaiting += p.waitingTime;
        totalTurnaround += p.turnaroundTime;
    }
    cout << "------------------------------------------------------------\n";

    double avgWaiting = totalWaiting / processes.size();
    double avgTurnaround = totalTurnaround / processes.size();

    cout << fixed << setprecision(1);
    cout << "Average Waiting Time = " << avgWaiting << " units\n";
    cout << "Average Turnaround Time = " << avgTurnaround << " units\n";
    cout << "------------------------------------------------------------\n";
    cout << "Simulation Completed Successfully.\n";
    cout << "------------------------------------------------------------\n";

    return 0;
}