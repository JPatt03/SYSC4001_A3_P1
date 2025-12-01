/**
 * @file interrupts.cpp
 * @author Sasisekhar Govind
 * @brief template main.cpp file for Assignment 3 Part 1 of SYSC4001
 * 
 */

#include "interrupts_101187314_101265900.hpp"

void FCFS(std::vector<PCB> &ready_queue) {
    std::sort( 
                ready_queue.begin(),
                ready_queue.end(),
                []( const PCB &first, const PCB &second ){
                    return (first.arrival_time > second.arrival_time); 
                } 
            );
}

void RR_EP(std::vector<PCB> &ready_queue, unsigned int quantum, PCB &running,
        unsigned int &slice_counter, std::vector<PCB> &job_list,
        std::string &execution_status, unsigned int current_time) {

    
    std::sort(ready_queue.begin(), ready_queue.end(), // Sort by PID, Lower PID is higher priority
              [](const PCB &a, const PCB &b){ return a.PID < b.PID; });

    
    if (running.PID != -1 && !ready_queue.empty() && ready_queue.front().PID < running.PID) { // Handle premption 
        if (running.remaining_time > 0) {
            execution_status += print_exec_status(current_time, running.PID, RUNNING, READY);
            running.state = READY;
            ready_queue.push_back(running);
        }

        
        running = ready_queue.front(); // Run the highest priority process
        ready_queue.erase(ready_queue.begin());
        running.state = RUNNING;
        slice_counter = 0;
        sync_queue(job_list, running);
        execution_status += print_exec_status(current_time, running.PID, READY, RUNNING);
        return;
    }

   
    if (running.PID == -1 && !ready_queue.empty()) { // If no process is running, load the next one
        running = ready_queue.front();
        ready_queue.erase(ready_queue.begin());
        running.state = RUNNING;
        slice_counter = 0;
        sync_queue(job_list, running);
        execution_status += print_exec_status(current_time, running.PID, READY, RUNNING);
        return;
    }

    
    if (running.PID != -1 && slice_counter >= quantum) { // If a process is running and the process had run for 1 quantum
        if (running.remaining_time > 0) { // And it has time left to execute
            execution_status += print_exec_status(current_time, running.PID, RUNNING, READY); // Put it in the ready state
            running.state = READY;
            ready_queue.push_back(running);
        }

        running.PID = -1; // Free the CPU
        slice_counter = 0; // Reset the slice counter

        if (!ready_queue.empty()) { // If the ready queue isn't empty
            running = ready_queue.front(); // Run the next process in the ready queue
            ready_queue.erase(ready_queue.begin());
            running.state = RUNNING;
            slice_counter = 0;
            sync_queue(job_list, running);
            execution_status += print_exec_status(current_time, running.PID, READY, RUNNING);
        }
    }
}






std::tuple<std::string> run_simulation(std::vector<PCB> list_processes) {

    std::vector<PCB> ready_queue;
    std::vector<PCB> wait_queue;
    std::vector<PCB> job_list;

    unsigned int current_time = 0;
    unsigned int quantum = 100;
    unsigned int rr_counter = 0;
    PCB running;
    idle_CPU(running);

    std::string execution_status = print_exec_header();

    while(!all_process_terminated(job_list) || job_list.empty()) {

        for (auto &process : list_processes) {
            if (process.arrival_time == current_time) {
                assign_memory(process);
                process.state = READY;
                ready_queue.push_back(process);
                job_list.push_back(process);
                execution_status += print_exec_status(current_time, process.PID, NEW, READY);
            }
        }
        // Handle Wait Queue
        for (size_t i = 0; i < wait_queue.size(); ++i) {
            wait_queue[i].time_waiting++; //Incriment the time the process has been waiting for I/O
            if (wait_queue[i].time_waiting >= wait_queue[i].io_duration) { // If IO has completed, go to ready state
                wait_queue[i].state = READY;
                wait_queue[i].time_waiting = 0;
                ready_queue.push_back(wait_queue[i]);
                execution_status += print_exec_status(current_time, wait_queue[i].PID, WAITING, READY);
                wait_queue.erase(wait_queue.begin() + i);
                --i;
            }
        }

        if (running.state == RUNNING && running.io_freq > 0 && // If the running process get's an IO request
            (running.processing_time - running.remaining_time) > 0 &&
            (running.processing_time - running.remaining_time) % running.io_freq == 0) {

            running.state = WAITING;
            running.time_waiting = 0;
            wait_queue.push_back(running);
            sync_queue(job_list, running);
            execution_status += print_exec_status(current_time, running.PID, RUNNING, WAITING); // Put it into the waiting state
        }

        RR_EP(ready_queue,quantum,running, rr_counter, job_list, execution_status, current_time); // Call Scehdualing Algoritmh 
 
        if (running.state != RUNNING && !ready_queue.empty()) { // If the current process is not running and the ready queue is not empty
            run_process(running, job_list, ready_queue, current_time); // Run the current process
            execution_status += print_exec_status(current_time, running.PID, READY, RUNNING); 
            rr_counter = 0;
        }

        if (running.state == RUNNING) { //If the current process is running
            running.remaining_time--; // Decrement remaining time every cycle
            rr_counter++; // Incriment the round robin counter to ensure that it will only run for 1 quantum at a time
            sync_queue(job_list, running);

            if (running.remaining_time == 0) {  // If the process is finished
                terminate_process(running, job_list); // Terminate it
                execution_status += print_exec_status(current_time + 1, running.PID, RUNNING, TERMINATED);
                idle_CPU(running);
            }
        }

        current_time++;  // incriment time counter
    }

    execution_status += print_exec_footer();
    return std::make_tuple(execution_status);
}


int main(int argc, char** argv) {

    //Get the input file from the user
    if(argc != 2) {
        std::cout << "ERROR!\nExpected 1 argument, received " << argc - 1 << std::endl;
        std::cout << "To run the program, do: ./interrutps <your_input_file.txt>" << std::endl;
        return -1;
    }

    //Open the input file
    auto file_name = argv[1];
    std::ifstream input_file;
    input_file.open(file_name);

    //Ensure that the file actually opens
    if (!input_file.is_open()) {
        std::cerr << "Error: Unable to open file: " << file_name << std::endl;
        return -1;
    }

    //Parse the entire input file and populate a vector of PCBs.
    //To do so, the add_process() helper function is used (see include file).
    std::string line;
    std::vector<PCB> list_process;
    while(std::getline(input_file, line)) {
        auto input_tokens = split_delim(line, ", ");
        auto new_process = add_process(input_tokens);
        list_process.push_back(new_process);
    }
    input_file.close();

    //With the list of processes, run the simulation
    auto [exec] = run_simulation(list_process);

    write_output(exec, "execution.txt");

    return 0;
}