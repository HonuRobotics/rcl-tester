#!/usr/bin/env nu

let result_dir = "_results_pingpong"
let runtime = 5

# rm -rf $result_dir
mkdir $result_dir

let log_file = $result_dir | path join $"(date now | format date "%Y-%m-%d-%T").log"
# let log_file = $result_dir | path join "log.txt"

let rates = [10, 200]
let payloads = [64, (128 * 1024), (1 * 1024 * 1024)]

# let rates = [200]
# let payloads = [(1 * 1024 * 1024)]

def cleanup [] {
    try {
        pkill pingpong
        pkill rmw_zenohd
    }
}

cleanup

$env.EXE = [ ros2 run rcl_tester_rcl pingpong ]

let env_selection = {
    "rmwc": {
        RMW_IMPLEMENTATION: "rmw_cyclonedds_cpp"
    },
    "rmwf": {
        RMW_IMPLEMENTATION: "rmw_fastrtps_cpp"
        FASTDDS_DEFAULT_PROFILES_FILE: "./scripts/fastdds_no_shm.xml"
    },
    "rmwz": {
        RMW_IMPLEMENTATION: "rmw_zenoh_cpp"
        USE_RMW_ZENOHD: true
        RUST_LOG: error
    }
}


def make_pong [] {
    taskset -c 0,2 ...$env.EXE --mode pong o+e> pong.log
}

def make_ping [payload: int, frequency: int] {
    let sample = $frequency * $runtime
    taskset -c 1,3 ...$env.EXE --mode ping -s $sample -p $payload -f $frequency
    # taskset -c 1,3 ...$env.RECORD --mode ping -s $sample -p $payload -f $frequency
}

let res = $rates | each {|rate|
    $payloads | each {|payload|
        $env_selection
        | transpose name local_env
        | each {|x|
            with-env $x.local_env {
                let txt = $"\n\n>>> Testing ($x.name)\n"
                $txt | save -a $log_file
                print $txt
                if "USE_RMW_ZENOHD" in $env {
                    job spawn { ros2 run rmw_zenoh_cpp rmw_zenohd }
                }
                let pong_id = job spawn { make_pong }

                sleep 1sec

                make_ping $payload $rate | tee { save -a $log_file }
                job kill $pong_id
                cleanup
            }
        }
    }
}
