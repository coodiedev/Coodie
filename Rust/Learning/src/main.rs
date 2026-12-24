use std::io;
fn main() {
    let mut op = String::new();
    println!`("What is the operator:");
    io::stdin()
        .read_line(&mut op)
        .expect("Failed to read input");

    let mut input1 = String::new();
    println!("What is the First Number:");
    io::stdin()
        .read_line(&mut input1)
        .expect("Failed to read input");
    let n1: i32 = input1.trim().parse().expect("Please enter a valid integer");
    let mut input2 = String::new();
    println!("What is the Second Number:");
    io::stdin()
        .read_line(&mut input2)
        .expect("Failed to read input");
    let n2: i32 = input2.trim().parse().expect("Please enter a valid integer");

    match op.trim() {
        "*" => println!("{}", n1 * n2),
        "+" => println!("{}", n1 + n2),
        "/" => {
            if n2 == 0 {
                println!("Cannot divide by zero");
            } else {
                println!("{}", n1 / n2);
            }
        }
        "-" => println!("{}", n1 - n2),
        _ => println!("Unknown operator"),
    }
}