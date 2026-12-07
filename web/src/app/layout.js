import "./globals.css";
import Navbar from "@/components/Navbar";

export const metadata = {
    title: "Nafiz-365 — Statically-Typed Programming Language & Bytecode VM",
    description:
        "Nafiz-365 (.nkt) is an indentation-based, statically-typed programming language with type inference, structs, functions, arrays, and a C Bytecode VM.",
};

export default function RootLayout({ children }) {
    return (
        <html lang="en">
            <body>
                <Navbar />
                {children}
            </body>
        </html>
    );
}
