import socket
import sys

HOST = "localhost"
PORT = 9000
MESSAGE_COUNT = 100
TIMEOUT = 5


def run_client(sensor_id, message_count):
    success_count = 0
    failure_count = 0
    timeout_count = 0
    current_message = 0

    try:
        with socket.create_connection((HOST, PORT), timeout=TIMEOUT) as s:
            with s.makefile("r", encoding="utf-8", newline="\n") as reader:

                for i in range(message_count):
                    current_message = i + 1

                    msg = f"{sensor_id},{i}.0,{1732500000 + i}\n"

                    s.sendall(msg.encode())
                    reply = reader.readline()

                    if reply == "":
                        failure_count += 1
                        print(f"{sensor_id}: Server disconnected unexpectedly "
                              f"at message {current_message}")
                        break

                    if reply == "OK\n":
                        success_count += 1
                    else:
                        failure_count += 1
                        print(f"{sensor_id}: Message {current_message} "
                              f"failed. Reply: {reply!r}")

    except socket.timeout:
        timeout_count += 1

        if current_message == 0:
            print(f"{sensor_id}: Timeout occurred during connection setup")
        else:
            print(f"{sensor_id}: Timeout occurred at message {current_message}")

    except OSError as e:
        failure_count += 1

        if current_message == 0:
            print(f"{sensor_id}: Connection setup failed: {e}")
        else:
            print(f"{sensor_id}: Socket error at message {current_message}: {e}")

    return success_count, failure_count, timeout_count


if __name__ == "__main__":

    successes, failures, timeouts = run_client("SENSOR_001", MESSAGE_COUNT)

    print("\n--- Test Summary ---")
    print(f"{successes}/{MESSAGE_COUNT} OK")
    print(f"Failures: {failures}")
    print(f"Timeouts: {timeouts}")

    if successes == MESSAGE_COUNT and failures == 0 and timeouts == 0:
        print("All tests passed!")
        sys.exit(0)
    else:
        print("Tests failed!")
        sys.exit(1)