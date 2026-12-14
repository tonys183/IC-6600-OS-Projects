# IC-6600-S.O-Proyecto0

## Project Description
This project consists of a computer simulation of a single-lane bridge connecting an eastern area to a western area. Because the bridge is narrow, traffic can only flow in one direction at a time. The main objective is to manage traffic flow using different strategies, maximizing bridge utilization, minimizing wait times, ensuring priority for emergency vehicles, and avoiding deadlocks.

This simulation represents a classic operating systems problem in which each entity (vehicles, officers, traffic lights) is implemented as a thread of execution. The bridge acts as a shared resource that requires strict synchronization.

## Management Strategies
The system implements four modes for traffic control:

1. **FIFO Mode ("Carnage"):** A vehicle enters the bridge if it is empty or if traffic is currently flowing in the same direction.
2. **Traffic Lights:** Coordinated traffic lights are used at both entrances. Traffic alternates according to predefined green and red light durations for each direction.
3. **Traffic Officers:** A specific number of consecutive vehicles ($K_1$) can cross in one direction, followed by another number ($K_2$) in the opposite direction. If no vehicles are waiting in the current direction, the right of way is immediately given to the opposite side.
4. **Priority for Ambulances:** This rule applies across all modes. If the first waiting vehicle is an ambulance, it is given priority to cross as soon as possible.

## Technical Specifications
- **Programming Language:** C.
- **Runtime Environment:** Standard Linux.
- **Concurrency Library:** Pthreads (POSIX).
- **Synchronization:** Mutexes and semaphore arrays are used to manage threads.
- **System Behavior:** 
  - Vehicles are generated according to an exponential distribution.
  - The speed of each car and the arrival of ambulances are assigned randomly within established ranges.
  - Messages are printed continuously to the console to describe simulation events.

## Configuration
The program requires initial parameters to be read from a configuration file. All parameters except the bridge length are defined independently for each direction of traffic. The file must include:
- Bridge length.
- Mean of the exponential distribution for times between arrivals.
- Average car speed.
- Lower and upper speed limits.
- $K_i$ values for the traffic officer strategy.
- Duration of the green traffic light.
