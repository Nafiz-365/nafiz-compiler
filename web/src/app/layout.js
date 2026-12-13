import "./globals.css";
import Navbar from "@/components/Navbar";

export const metadata = {
    title: "Mini Compiler — Compiler Construction Lab",
    description:
        "Mini programming language compiler with Flex, Bison, AST, semantic analysis, symbol table, and TAC.",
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
